#pragma once

#define BTREE_DEBUG

#include "concise_tree.h"
#include "agent_client.h"

#include <rte_common.h>
#include <cstdio>
#include <string>
#include <cstdint>
#include <cinttypes>
#include <set>
#include <unordered_map>
#include <unordered_set>

#define LPM_TXT_FILEPATH \
    "/home/lab1806/yinqh/bplus-tree-p4-offloading/switch/lpm_offloading_cmds.txt"
#define REMOTE_OFFLOAD_COMMAND \
    "cd /home/lab1806/yinqh/bplus-tree-p4-offloading/switch && nsenter -t 1 -n -- bash remote_offload.sh"
#define REMOTE_CLEAR_COMMAND \
    "cd /home/lab1806/yinqh/bplus-tree-p4-offloading/switch && nsenter -t 1 -n -- bash remote_clear.sh"

#define LPM_CACHE_CAPACITY 73000

void btree_init(string filepath, bmap &bt, ConciseTree &ctree, int max_offload_nodes,
                AgentClient *agent) {
    /* Create KV database */
    vector<tuple<KeyType, ValueType, long long>> dataset;
    if (!filepath.empty()) {
        readDatabase(dataset, filepath);  // unsorted
    } else {
        dataset = {
            {12, 1212, 2}, {15, 1515, 1}, {8, 8888, 1}, {4, 4444, 1}, {5, 5555, 1},
            {1, 1111, 1},  {2, 2222, 1},  {3, 3333, 2}, {6, 6666, 5}, {7, 7777, 4},
        };
    };

    vector<pair<KeyType, ValueType>> kv_sorted;
    std::unordered_map<KeyType, long long> key_to_freq;
    for (const auto &tp : dataset) {
        kv_sorted.emplace_back(std::get<0>(tp), std::get<1>(tp));
        key_to_freq[std::get<0>(tp)] = std::get<2>(tp);
    }
    sort(kv_sorted.begin(), kv_sorted.end());  // sort by key

    // Organize the database into a B+ tree
    bt.bulk_load(kv_sorted.begin(), kv_sorted.end());
    printf("stx btree: size %zu, layers %u\n", bt.size(), bt.tree.m_root->level + 1);

    // Generate a concise representation of the B+ tree
    ctree.key_to_freq = key_to_freq;
    ctree.traverse_tree(bt);
    printf("ctree: layers %u\n", ctree.root->level + 1);

    ctree.solve_greedy(max_offload_nodes);
    printf("Number of nodes to offload: %zu\n", ctree.offloaded_nodes.size());

    // validQueryUsingPtr(dataset, bt, offloading_nodes);

    // offload_all_prefixes(ctree.offloaded_nodes);
    for (auto &node : ctree.offloaded_nodes) {
        int idx = 0;
        node->filterOutEmptyPrefix(node->prefix_entries, idx);
    }

    int total_prefix_num = 0, valid_prefix_num = 0, unique_prefix_num = 0;
    for (ConciseNode *cn : ctree.offloaded_nodes) {
        total_prefix_num += cn->prefix_entries.size();
        valid_prefix_num += cn->numValidPrefix();
    }

    // Extract offload LPMs from offload nodes
    vector<PrefixEntryWithPtr> offload_lpms;
    std::set<pair<KeyType, int>> existed;
    for (const ConciseNode *c_node : ctree.offloaded_nodes) {
        for (const PrefixEntry &pf : c_node->prefix_entries) {
            if (pf.offload_flag &&
                existed.find(std::make_pair(pf.prefix, pf.prefix_length)) == existed.end()) {
                existed.insert(std::make_pair(pf.prefix, pf.prefix_length));
                unique_prefix_num++;
                offload_lpms.emplace_back(pf.prefix, pf.prefix_length,
                                          (uint64_t)(c_node->btree_node_ptr));
            }
        }
    }

    if (unique_prefix_num > LPM_CACHE_CAPACITY) {
        printf("WARNING: prefix number exceeds capacity, abort offloading.\n");
    }
    else if (agent) {
        printf("calling agent\n");
        agent->UpdatePrefixEntries({}, offload_lpms);
    } else {
        printf("writing to lpm_offloading_cmds.txt\n");
        if (!agent) {
            FILE *fp = fopen(LPM_TXT_FILEPATH, "w");
            if (!fp) {
                rte_exit(EXIT_FAILURE, "cannot open lpm_offloading_cmds.txt\n");
            }
            const char *tablename = "bfrt.kvp_cache_tcam.pipe.Ingress.kvp_cache.cache_tcam";
            fprintf(fp, "%s.clear()\n", tablename);
            for (const PrefixEntryWithPtr &lpm : offload_lpms) {
                fprintf(fp, "%s.add_with_lpm_hit(%#" PRIx64 ", %d, %#" PRIx64 ")\n", tablename,
                        lpm.prefix, lpm.prefix_length, lpm.pointer);
            }
            fclose(fp);
        }

        if (max_offload_nodes > 0) {
            system(REMOTE_OFFLOAD_COMMAND);
            printf("remote offloading done\n");
        }
        else {
            system(REMOTE_CLEAR_COMMAND);
            printf("remote clearing done\n");
        }
    }

    printf(
        "dataset size %zu, total_prefix_num %d, valid_prefix_num %d, unique_prefix_num "
        "%d, key/prefix ratio %g\n",
        dataset.size(), total_prefix_num, valid_prefix_num, unique_prefix_num,
        1.0 * valid_prefix_num / dataset.size());
}
