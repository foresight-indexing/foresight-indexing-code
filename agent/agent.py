#!/usr/bin/python3
import logging
import json
from concurrent import futures
from typing import Dict, Tuple, Sequence

import grpc
from grpc_reflection.v1alpha import reflection
from google.protobuf.json_format import MessageToDict
import google.rpc.status_pb2 as status_pb2

import agent_pb2
import agent_pb2_grpc
import bfruntime_pb2
import bfruntime_pb2_grpc
from bfruntime_pb2_grpc import BfRuntimeStub

P4_NAME = 'kvp_cache_tcam'
DEVICE_ID = 0
CLIENT_ID = 42
PIPE_ID = 0xffff
ATOMICITY = bfruntime_pb2.WriteRequest.CONTINUE_ON_ERROR

local_dp = dict()  # (prefix, prefix_length) -> pointer


def get_forwarding_pipeline_config(stub: BfRuntimeStub) -> dict:
    logging.info("getting forwarding pipeline config from bfruntime")
    req = bfruntime_pb2.GetForwardingPipelineConfigRequest(
        device_id=0,
        client_id=0
    )
    rsp = stub.GetForwardingPipelineConfig(req)
    assert rsp.config[0].p4_name == P4_NAME
    assert rsp.config[0].profiles[0].profile_name == 'pipe'
    context = json.loads(rsp.config[0].bfruntime_info)

    table_configs = dict()
    for _table in context['tables']:
        table_name, table_cfg = _table['name'], dict()
        table_cfg['id'] = _table['id']

        key_configs = dict()
        for _key in _table['key']:
            key_name, key_cfg = _key['name'], dict()
            key_cfg['id'] = _key['id']
            key_cfg['match_type'] = _key['match_type']
            key_configs[key_name] = key_cfg
        table_cfg['keys'] = key_configs

        if 'action_specs' in _table:
            # print(table_name)
            action_configs = dict()
            for _action in _table['action_specs']:
                action_name, action_cfg = _action['name'], dict()
                action_cfg['id'] = _action['id']

                acdata_configs = dict()
                for _data in _action['data']:
                    acdata_name, acdata_cfg = _data['name'], dict()
                    acdata_cfg['id'] = _data['id']
                    acdata_configs[acdata_name] = acdata_cfg
                action_cfg['data'] = acdata_configs

                action_configs[action_name] = action_cfg
            table_cfg['actions'] = action_configs

        table_configs[table_name] = table_cfg
    return table_configs


def init_send_table(stub: BfRuntimeStub, port_mapping: dict):
    tbcfg = TABLE_CONFIGS['pipe.Ingress.send_table']
    updates = []
    for port_from, port_to in port_mapping.items():
        key = bfruntime_pb2.TableKey(
            fields=[bfruntime_pb2.KeyField(
                field_id=tbcfg['keys']['ig_intr_md.ingress_port']['id'],
                exact=bfruntime_pb2.KeyField.Exact(value=port_from.to_bytes(2, 'big'))
            )]
        )
        data = bfruntime_pb2.TableData(
            action_id=tbcfg['actions']['Ingress.send']['id'],
            fields=[bfruntime_pb2.DataField(
                    field_id=tbcfg['actions']['Ingress.send']['data']['port']['id'],
                    stream=port_to.to_bytes(2, 'big')
                    )]
        )
        update = bfruntime_pb2.Update(
            type=bfruntime_pb2.Update.INSERT,
            entity=bfruntime_pb2.Entity(
                table_entry=bfruntime_pb2.TableEntry(
                    table_id=tbcfg['id'],
                    key=key,
                    data=data,
                    is_default_entry=False)
            )
        )
        updates.append(update)

    bfrt_write_updates(stub, updates)


def bfrt_write_updates(stub: BfRuntimeStub, updates: Sequence[bfruntime_pb2.Update]):
    logging.debug(f"bfrt_write_updates writing {len(updates)} updates")
    req = bfruntime_pb2.WriteRequest(
        target=bfruntime_pb2.TargetDevice(device_id=DEVICE_ID, pipe_id=PIPE_ID),
        client_id=CLIENT_ID,
        updates=updates,
        atomicity=ATOMICITY,
        p4_name=P4_NAME
    )

    ret_ok, ret_msg = False, "Unfinished."
    rsp = bfruntime_pb2.WriteResponse()
    try:
        rsp = stub.Write(req)
        ret, ret_msg = True, f"Written {len(updates)} updates."
    except Exception as ex:
        logging.error(ex)
        ret, ret_msg = False, str(ex)
    logging.debug(f"bfrt repond with: {MessageToDict(rsp)}")
    return ret, ret_msg


def update_prefix_entries_build(prefix_updates: Sequence[agent_pb2.PrefixEntryUpdate]):
    tbcfg = TABLE_CONFIGS['pipe.Ingress.kvp_cache.cache_tcam']
    updates = []

    for pu in prefix_updates:
        prefix = pu.prefix_entry.prefix
        prefix_length = pu.prefix_entry.prefix_length
        pointer = pu.prefix_entry.pointer
        prefix_tuple = (prefix, prefix_length)

        if pu.type == agent_pb2.PrefixEntryUpdate.DEL:
            if prefix_tuple in local_dp:
                logging.debug("delete ({}, {}) cache hit, bfruntime DELETE".format(hex(prefix), prefix_length))
                bfrt_update_type = bfruntime_pb2.Update.DELETE
                local_dp.pop(prefix_tuple)
            else:
                logging.debug("delete ({}, {}) cache miss, do nothing".format(hex(prefix), prefix_length))
                continue
        else:
            if prefix_tuple not in local_dp:
                logging.debug("local cache miss ({}, {}), bfruntime INSERT, ptr {}".format(
                    hex(prefix), prefix_length, hex(pointer)))
                bfrt_update_type = bfruntime_pb2.Update.INSERT
            elif local_dp[prefix_tuple] != pu.prefix_entry.pointer:
                logging.debug(
                    "local cache hit ({}, {}) with different pointer, bfruntime MODIFY, old ptr {}, new ptr {}".format(
                        hex(prefix), prefix_length, local_dp[prefix_tuple],
                        hex(pointer)))
                bfrt_update_type = bfruntime_pb2.Update.MODIFY
            else:
                logging.debug(
                    "local cache hit ({}, {}) with unchanged pointer, do nothing, ptr {}".format(
                        hex(prefix), prefix_length, hex(pointer)))
                continue
            local_dp[prefix_tuple] = pointer

        bfrt_key = bfruntime_pb2.TableKey(
            fields=[bfruntime_pb2.KeyField(
                field_id=tbcfg['keys']['hdr.kvp.key']['id'],
                lpm=bfruntime_pb2.KeyField.LPM(value=prefix.to_bytes(8, 'big'), prefix_len=prefix_length)
            )]
        )
        bfrt_data = bfruntime_pb2.TableData(
            action_id=tbcfg['actions']['Ingress.kvp_cache.lpm_hit']['id'],
            fields=[bfruntime_pb2.DataField(
                field_id=tbcfg['actions']['Ingress.kvp_cache.lpm_hit']['data']['pointer']['id'],
                stream=pointer.to_bytes(8, 'big')
            )]
        )
        update = bfruntime_pb2.Update(
            type=bfrt_update_type,
            entity=bfruntime_pb2.Entity(
                table_entry=bfruntime_pb2.TableEntry(
                    table_id=tbcfg['id'],
                    key=bfrt_key,
                    data=bfrt_data,
                    is_default_entry=False)
            )
        )
        updates.append(update)

    return updates


class AgentServicer(agent_pb2_grpc.AgentServiceServicer):
    def __init__(self, stub):
        self.stub = stub

    def UpdatePrefixEntries(self, req, context):
        logging.info("\033[92m[RPC] request:\033[0m {} update(s)".format(len(req.updates)))
        logging.debug("request body: {}".format(MessageToDict(req)))
        updates = update_prefix_entries_build(req.updates)
        if len(updates) != 0:
            ret_ok, ret_msg = bfrt_write_updates(self.stub, updates)
        else:
            ret_ok, ret_msg = True, "Empty configs to set"

        rsp = agent_pb2.CommonResponse(ok=ret_ok, msg=ret_msg)
        logging.info(f"\033[92m[RPC] respond:\033[0m {MessageToDict(rsp)}")
        return rsp


def serve(stub):
    server = grpc.server(futures.ThreadPoolExecutor(max_workers=10))
    agent_pb2_grpc.add_AgentServiceServicer_to_server(AgentServicer(stub), server)
    SERVICE_NAMES = (
        agent_pb2.DESCRIPTOR.services_by_name['AgentService'].full_name,
    )
    reflection.enable_server_reflection(SERVICE_NAMES, server)
    server.add_insecure_port('[::]:50051')
    logging.info("agent server starts listening")
    server.start()
    server.wait_for_termination()


if __name__ == '__main__':
    LOG_FORMAT = "\033[94m%(asctime)s|%(levelname)s|%(filename)s:%(lineno)d: \033[0m%(message)s"
    logging.basicConfig(level=logging.INFO, format=LOG_FORMAT)

    channel = grpc.insecure_channel('162.105.146.65:50052')
    stub = BfRuntimeStub(channel)

    global TABLE_CONFIGS
    TABLE_CONFIGS = get_forwarding_pipeline_config(stub)
    print(TABLE_CONFIGS['pipe.Ingress.send_table'])
    print(TABLE_CONFIGS['pipe.Ingress.kvp_cache.cache_tcam'])

    # init_send_table(stub, {128: 144, 144: 128})

    serve(stub)
