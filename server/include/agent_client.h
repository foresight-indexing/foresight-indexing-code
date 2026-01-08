#pragma once

#include "concise_tree.h"

#include "agent_pb/agent.grpc.pb.h"
#include "agent_pb/agent.pb.h"

#include <grpc/grpc.h>
#include <grpcpp/channel.h>
#include <grpcpp/client_context.h>
#include <grpcpp/create_channel.h>
#include <grpcpp/security/credentials.h>

#include <iostream>
#include <vector>
#include <memory>

using grpc::Channel;
using grpc::ClientAsyncResponseReader;
using grpc::ClientContext;
using grpc::ClientReader;
using grpc::ClientReaderWriter;
using grpc::ClientWriter;
using grpc::CompletionQueue;
using grpc::Status;

using prefixagent::AgentService;
using prefixagent::CommonResponse;
using prefixagent::PrefixEntryUpdate;
using prefixagent::UpdatePrefixEntriesRequest;

struct PrefixEntryWithPtr {
    uint64_t prefix;
    int prefix_length;
    uint64_t pointer;

    PrefixEntryWithPtr(uint64_t prefix_, int prefix_length_, uint64_t pointer_)
        : prefix(prefix_), prefix_length(prefix_length_), pointer(pointer_) {}
};

class AgentClient {
  public:
    explicit AgentClient(std::shared_ptr<Channel> channel, ConciseTree* ctree_)
        : stub_(AgentService::NewStub(channel)), ctree(ctree_) {}

    void UpdatePrefixEntries(const std::vector<PrefixEntryWithPtr>& del_lpms,
                             const std::vector<PrefixEntryWithPtr>& set_lpms) {
        UpdatePrefixEntriesRequest req;
        for (const PrefixEntryWithPtr& lpm : del_lpms) {
            PrefixEntryUpdate* update = req.add_updates();
            update->set_type(update->DEL);

            update->mutable_prefix_entry()->set_prefix(lpm.prefix);
            update->mutable_prefix_entry()->set_prefix_length(lpm.prefix_length);
            update->mutable_prefix_entry()->set_pointer(lpm.pointer);
        }
        for (const PrefixEntryWithPtr& lpm : set_lpms) {
            PrefixEntryUpdate* update = req.add_updates();
            update->set_type(update->SET);

            update->mutable_prefix_entry()->set_prefix(lpm.prefix);
            update->mutable_prefix_entry()->set_prefix_length(lpm.prefix_length);
            update->mutable_prefix_entry()->set_pointer(lpm.pointer);
        }

        AsyncClientCall* call = new AsyncClientCall;
        call->response_reader = stub_->PrepareAsyncUpdatePrefixEntries(&call->context, req, &cq_);
        call->response_reader->StartCall();
        call->response_reader->Finish(&call->rsp, &call->status, (void*)call);

        printf("\033[92m[RPC]\033[0m async call sent\n");
    }

    void AsyncCompleteRpc() {
        void* got_tag;
        bool ok = false;

        // Block until the next result is available in the completion queue "cq".
        while (cq_.Next(&got_tag, &ok)) {
            AsyncClientCall* call = static_cast<AsyncClientCall*>(got_tag);
            GPR_ASSERT(ok);
            if (call->status.ok()) {
                printf("\033[92m[RPC]\033[0m got async response: ok: %s, msg: %s\n",
                       call->rsp.ok() ? "true" : "false", call->rsp.msg().c_str());
                ctree->update_info[ctree->prev_info].task_done = true;
            } else {
                fprintf(stderr, "\033[92m[RPC]\033[0m async failed: %s\n",
                        call->status.error_message().c_str());
            }
            delete call;
        }
    }

    void AsyncUpdate() {
        while (1) {
            std::unique_lock<std::mutex> guard(ctree->update_lock);
            ctree->update_cv.wait(guard);

            printf("Async update thread awaken, now scheduling\n");

            vector<PrefixEntryWithPtr> del_lpms, set_lpms;
            for (const ConciseNode &cnode : ctree->update_info[ctree->prev_info].delete_cnodes) {
                for (const auto &pr : cnode.prefix_entries) {
                    del_lpms.emplace_back(pr.prefix, pr.prefix_length, 0);
                }
            }
            for (const ConciseNode *cnode : ctree->update_info[ctree->prev_info].reoffload_cnodes) {
                for (const auto &pr : cnode->prefix_entries) {
                    set_lpms.emplace_back(pr.prefix, pr.prefix_length,
                                          (uint64_t)cnode->btree_node_ptr);
                }
            }
            if (del_lpms.size() + set_lpms.size() > 0)
                UpdatePrefixEntries(del_lpms, set_lpms);  // Offload to P4
            else
                ctree->update_info[ctree->prev_info].task_done = true;
        }
    }

  private:
    ConciseTree* ctree;

    struct AsyncClientCall {
        CommonResponse rsp;
        ClientContext context;
        Status status;
        std::unique_ptr<ClientAsyncResponseReader<CommonResponse>> response_reader;
    };

    std::unique_ptr<AgentService::Stub> stub_;
    CompletionQueue cq_;
};