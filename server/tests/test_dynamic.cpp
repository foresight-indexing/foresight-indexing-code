#define BTREE_SLOTS 5
#define BTREE_DEBUG

#include "../include/concise_tree.h"
#include <cstdio>
#include <string>
#include <cstdint>
#include <cinttypes>
#include <unordered_map>
#include <unordered_set>
#include <cassert>
using namespace std;

void print_cnode(ConciseNode* cnode, int depth) {
    for (int d = 0; d < depth; d++) printf("  ");
    if (cnode->isleaf()) printf("*");
    printf("(%p->%p) keyNum=%zu, children=%zu\n", cnode, cnode->btree_node_ptr, cnode->keyNum,
           cnode->children.size());

    if (!cnode->isleaf()) {
        assert(cnode->keyNum + 1 == cnode->children.size());
        assert(cnode->keyNum == ((bt_inner_t*)cnode->btree_node_ptr)->slotuse);
    } else {
        assert(cnode->keyNum == ((bt_leaf_t*)cnode->btree_node_ptr)->slotuse);
    }

    for (int i = 0; i < cnode->children.size(); i++) {
        assert(cnode->children[i]->btree_node_ptr ==
               ((bt_inner_t*)cnode->btree_node_ptr)->childid[i]);
        print_cnode(cnode->children[i], depth + 1);
    }
}

int main() {
    string filepath =
        "/home/lab1806/zhangyx/bplus-tree-p4-offloading-server/datasets/"
        "zipf1.6_1000000_5000000.dat";
    filepath.clear();

    vector<tuple<KeyType, ValueType, long long>> dataset;
    if (!filepath.empty()) {
        readDatabase(dataset, filepath);  // unsorted
    } else {
        dataset = {{1, 1111, 1}, {2, 2222, 1}, {3, 3333, 1}};
        // dataset = {
        //     {12, 1212, 2}, {15, 1515, 1}, {8, 8888, 1}, {4, 4444, 1}, {5, 5555, 1},
        //     {1, 1111, 1},  {2, 2222, 1},  {3, 3333, 2}, {6, 6666, 5}, {7, 7777, 4},
        // };
    };

    vector<pair<KeyType, ValueType>> kv_sorted;
    std::unordered_map<KeyType, long long> key_to_freq;
    for (const auto& tp : dataset) {
        kv_sorted.emplace_back(std::get<0>(tp), std::get<1>(tp));
        key_to_freq[std::get<0>(tp)] = std::get<2>(tp);
    }
    sort(kv_sorted.begin(), kv_sorted.end());  // sort by key

    // Organize the database into a B+ tree
    bmap bt;
    bt.bulk_load(kv_sorted.begin(), kv_sorted.end());

    ConciseTree ctree;
    ctree.key_to_freq = key_to_freq;

    ctree.traverse_tree(bt);
    printf("ctree: layers %u\n", ctree.root->level + 1);

    ctree.solve_greedy(1000);
    printf("Number of nodes to offload: %zu\n", ctree.offloaded_nodes.size());

    offload_all_prefixes(ctree.offloaded_nodes);

    unordered_map<KeyType, ValueType> ground_truth;
    for (auto kv : kv_sorted) {
        ground_truth[kv.first] = kv.second;
    }

    // 从这里开始插入
    int N = 100000;
    for (int i = 1; i <= N; i++) {
        KeyType k = rand();
        ValueType v = rand();
        ground_truth[k] = v;
        bt[k] = v;
        if (true || !ctree.delete_cnodes.empty()) {
            printf("i=%d, key=%lu, value=%lu\n", i, k, v);
        }

        // 打印本次操作导致的节点变化
        assert(ctree.delete_cnodes.size() == ctree.reoffload_cnodes.size());
        for (int i = 0; i < ctree.delete_cnodes.size(); i++) {
            printf("delete node (%lu, %lu), reload node (%lu, %lu), reload prefixes: ",
                   ctree.delete_cnodes[i].minKey, ctree.delete_cnodes[i].maxKey,
                   ctree.reoffload_cnodes[i]->minKey, ctree.reoffload_cnodes[i]->maxKey);
            for (auto pr : ctree.reoffload_cnodes[i]->prefix_entries) {
                printf("%lu/%d, ", pr.prefix, pr.prefix_length);
            }
            printf("\n");
        }
        ctree.delete_cnodes.clear();
        ctree.reoffload_cnodes.clear();
    }

    printf("-----------------------\n");

    // 从这里开始删除
    int count = 0;
    for (auto kv : ground_truth) {
        KeyType k = kv.first;
        printf("erasing %d: %lu\n", count++, k);
        bt.erase(k);
        ctree.ctree_check();
        // 打印本次操作导致的节点变化
        assert(ctree.delete_cnodes.size() == ctree.reoffload_cnodes.size());
        for (int i = 0; i < ctree.delete_cnodes.size(); i++) {
            printf("delete node (%lu, %lu), reload node (%lu, %lu), reload prefixes: ",
                   ctree.delete_cnodes[i].minKey, ctree.delete_cnodes[i].maxKey,
                   ctree.reoffload_cnodes[i]->minKey, ctree.reoffload_cnodes[i]->maxKey);
            for (auto pr : ctree.reoffload_cnodes[i]->prefix_entries) {
                printf("%lu/%d, ", pr.prefix, pr.prefix_length);
            }
            printf("\n");
        }
        ctree.delete_cnodes.clear();
        ctree.reoffload_cnodes.clear();
    }
    // print_cnode(ctree.root, 0);

    return 0;
}
