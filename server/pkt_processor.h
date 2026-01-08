#pragma once

#include "include/types.h"
#include "include/agent_client.h"

#include <stdint.h>
#include <inttypes.h>
#include <rte_eal.h>
#include <rte_ethdev.h>
#include <rte_cycles.h>
#include <rte_lcore.h>
#include <rte_mbuf.h>
#include <algorithm>

#define KVP_PORT 8899

struct __attribute__((packed)) KVPHeader {
    uint8_t opcode;
    uint8_t rescode;
    uint64_t key;
    uint64_t value;
    uint64_t pointer;
};

struct PktMetadata {};



bool process_kvp(bmap &bt, ConciseTree &ctree, AgentClient *agent, KVPHeader *kvp_hdr) {
    uint8_t opcode = kvp_hdr->opcode;
    uint64_t kvp_key = rte_be_to_cpu_64(kvp_hdr->key);
    uint64_t kvp_value = rte_be_to_cpu_64(kvp_hdr->value);
    uint64_t kvp_pointer = rte_be_to_cpu_64(kvp_hdr->pointer);
    /* printf("recvd kvp op=%u, key=0x%" PRIx64 ", ptr=%" PRIx64 "", opcode, kvp_key, kvp_pointer); */

    KeyType key = (KeyType)kvp_key;

    bool ok = false;
    ValueType val = 0;
    switch (opcode) {
        case 1:  // KVP Get
            if (kvp_pointer && ctree.check_valid_ptr((void *)kvp_pointer)) { 
                val = bt.query_from_ptr((KeyType)kvp_key, (void *)kvp_pointer);
                ok = true;
            } else {
                val = bt.query_from_ptr((KeyType)kvp_key, (void *)bt.tree.m_root);
                ok = true;
            }
            // printf("key %llu, ptr %p, val %llu\n", kv_key, kv_pointer, val);
            break;
        case 2:  // KVP Put
        {
            bt[(KeyType)kvp_key] = (ValueType)kvp_value;
            val = (ValueType)kvp_value;
            ctree.try_scheduling();
            ok = true;
            break;
        }
        case 3:  // KVP Delete
            assert(false);
        default:
            ok = false;
    }
    /* printf("    ok=%s, value=%" PRIx64 "\n", ok ? "true" : "false", val); */

    /* Modify KVP packet */
    kvp_hdr->opcode = 0;  // 0 for reply
    kvp_hdr->rescode = ok ? 0 : 1;
    kvp_hdr->value = ok ? rte_cpu_to_be_64(val) : -1;

    return ok;
}

void process_packet(bmap &bt, ConciseTree &ctree, AgentClient *agent, struct rte_mbuf *buf) {
    uint8_t *ptr = rte_pktmbuf_mtod(buf, uint8_t *);

    struct rte_ether_hdr *eth_hdr;
    struct rte_ipv4_hdr *ipv4_hdr;
    struct rte_udp_hdr *udp_hdr;
    struct KVPHeader *kvp_hdr;

    /* Parsing Ethernet */
    eth_hdr = (struct rte_ether_hdr *)ptr;
    uint16_t ether_type = rte_be_to_cpu_16(eth_hdr->ether_type);
    switch (ether_type) {
        case RTE_ETHER_TYPE_IPV4:
            ptr += sizeof(struct rte_ether_hdr);
            break;
        default:
            printf("Not IPv4. Ignoring.\n");
            return;
    }

    /* Parsing IPv4 */
    ipv4_hdr = (struct rte_ipv4_hdr *)ptr;
    uint8_t next_proto_id = ipv4_hdr->next_proto_id;
    switch (next_proto_id) {
        case IPPROTO_UDP:
            ptr += (ipv4_hdr->version_ihl & RTE_IPV4_HDR_IHL_MASK) * RTE_IPV4_IHL_MULTIPLIER;
            break;
        default:
            printf("Not UDP. Ignoring.\n");
            return;
    }

    /* Parsing UDP */
    udp_hdr = (struct rte_udp_hdr *)ptr;
    uint16_t dport = rte_be_to_cpu_16(udp_hdr->dst_port);
    ptr += sizeof(struct rte_udp_hdr);
    /* switch (dport) {
        case KVP_PORT:
            ptr += sizeof(struct rte_udp_hdr);
            break;
        default:
            printf("Not expected UDP port %u. Ignoring.\n", dport);
            return;
    } */

    /* Parsing KVP */
    kvp_hdr = (KVPHeader *)ptr;
    bool ok = process_kvp(bt, ctree, agent, kvp_hdr);
    if (!ok) printf("process_kvp failed\n");

    /* Construct reply packet */
    rte_be16_t temp16 = udp_hdr->dst_port;
    udp_hdr->dst_port = udp_hdr->src_port;
    udp_hdr->src_port = temp16;

    rte_be32_t temp32 = ipv4_hdr->dst_addr;
    ipv4_hdr->dst_addr = ipv4_hdr->src_addr;
    ipv4_hdr->src_addr = temp32;

    rte_ether_addr temp_mac = eth_hdr->dst_addr;
    eth_hdr->dst_addr = eth_hdr->src_addr;
    eth_hdr->src_addr = temp_mac;
}