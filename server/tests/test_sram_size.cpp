#define BTREE_DEBUG
// #define BTREE_SLOTS 3

#include "../include/concise_tree.h"
#include <cstdio>
#include <string>
#include <cstdint>
#include <cinttypes>
#include <climits>
#include <unordered_map>
#include <unordered_set>
using namespace std;

vector<PrefixEntry> GetPfsGreedy(bmap &bt, std::unordered_map<KeyType, long long> &key_to_freq,
                                 int max_offload_nodes) {
    // Generate a concise representation of the B+ tree
    ConciseTree ctree;
    ctree.key_to_freq = key_to_freq;
    ctree.traverse_tree(bt);
    printf("ctree: layers %u\n", ctree.root->level + 1);

    ctree.solve_greedy(max_offload_nodes);
    printf("Number of nodes to offload: %zu\n", ctree.offloaded_nodes.size());

    vector<PrefixEntry> pfs;
    for (ConciseNode *cnode : ctree.offloaded_nodes) {
        int inner_idx = 0;
        cnode->filterOutEmptyPrefix(cnode->prefix_entries, inner_idx);
        for (const PrefixEntry &pf : cnode->prefix_entries) {
            if (pf.offload_flag) pfs.push_back(pf);
        }
    }
    return pfs;
}

vector<PrefixEntry> GetPfsLeaves(bmap &bt) {
    vector<ConciseNode> cnv;
    auto p = bt.tree.m_headleaf;
    while (p) {
        auto min_key = p->slotkey[0];
        auto max_key = p->slotkey[p->slotuse - 1];
        ConciseNode cn(min_key, max_key, p->slotuse, p);
        cnv.push_back(cn);
        auto pc = GetCover(min_key, max_key).getResult();
        // printf("Traversing at LEAF: min %#lx ~ max %#lx\n", min_key, max_key);
        // for (auto cover : pc) {
        //     printf("%#lx/%d\n", cover.first, cover.second);
        // }
        p = p->nextleaf;
    }
    printf("Num of leaves: %zu\n", cnv.size());

    // filterPrefixCover(bt, cnv);  // Replaced by filterOutEmptyPrefix

    vector<PrefixEntry> pfs;
    for (auto cleaf : cnv) {
        int inner_idx = 0;
        cleaf.filterOutEmptyPrefix(cleaf.prefix_entries, inner_idx);
        for (auto pf : cleaf.prefix_entries) {
            if (pf.offload_flag) pfs.push_back(pf);
        }
    }
    return pfs;
}

void run_original_prefix_lengths(const vector<PrefixEntry> &pfs) {
    vector<int> plen_buckets(65, 0);  // Original prefix lengths
    for (const PrefixEntry pf : pfs) {
        assert(pf.offload_flag);
        plen_buckets[pf.prefix_length] += 1;
    }

    for (int i = 0; i < 65; i++) {
        double ratio = (double)plen_buckets[i] / pfs.size();
        printf("%d\t%d\t%.2f%%\n", i, plen_buckets[i], ratio * 100);
    }
    printf("total filtered prefix entry num %zu\n", pfs.size());
}

void run_sram(const vector<PrefixEntry> &pfs, const vector<int> &tables) {
    assert(is_sorted(tables.begin(), tables.end()));
    assert(tables.back() == 64);

    vector<uint64_t> cnts(tables.size(), 0);  // Tables' occupation after push

    for (const PrefixEntry pf : pfs) {
        assert(pf.offload_flag);

        auto lb = lower_bound(tables.begin(), tables.end(), pf.prefix_length);
        int table_idx = distance(tables.begin(), lb);
        int cnt = pow(2, tables[table_idx] - pf.prefix_length);
        cnts[table_idx] += cnt;
    }

    uint64_t total_space_bits = 0;
    for (int i = 0; i < cnts.size(); i++) {
        uint64_t space_bits = (tables[i] + 64) * cnts[i];
        total_space_bits += space_bits;
        printf(
            "cnts[%d], table name em_table_%d, key bits %d, table entry num %lu, space bits %lu\n",
            i, tables[i], tables[i], cnts[i], space_bits);
    }
    printf("total_space_bits %lu\n", total_space_bits);
}

void run_emlpm(const vector<PrefixEntry> &pfs, const vector<int> &tables) {
    assert(is_sorted(tables.begin(), tables.end()));
    assert(tables[0] == 0);

    vector<uint64_t> cnts(tables.size(), 0);  // Tables' occupation after push

    for (const PrefixEntry &pf : pfs) {
        assert(pf.offload_flag);

        auto ub = upper_bound(tables.begin(), tables.end(), pf.prefix_length);
        int table_idx = distance(tables.begin(), ub) - 1;
        cnts[table_idx] += 1;  // One prefix, one entry. No pushing
    }

    uint64_t total_sram_space_bits = 0;
    uint64_t total_tcam_space_bits = 0;
    for (int i = 0; i < cnts.size(); i++) {
        uint64_t sram_space_bits = (tables[i] + 64) * cnts[i];  // action data included
        uint64_t tcam_space_bits = (64 - tables[i]) * cnts[i];
        total_sram_space_bits += sram_space_bits;
        total_tcam_space_bits += tcam_space_bits;
        printf(
            "cnts[%d], table name emlpm_table_%d, em|lpm bits %d|%d, table entry num %lu, sram "
            "space bits %lu, tcam space bits %lu\n",
            i, tables[i], tables[i], 64 - tables[i], cnts[i], sram_space_bits,
            total_tcam_space_bits);
    }
    printf("total_sram_space_bits %lu, total_tcam_space_bits %lu\n", total_sram_space_bits,
           total_tcam_space_bits);
}

int main(int argc, char *argv[]) {
    string filepath;
    filepath = "../../datasets/zipf1.6_1000000_5000000.dat";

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
    bmap bt;
    bt.bulk_load(kv_sorted.begin(), kv_sorted.end());
    printf("stx btree: size %zu, layers %u\n", bt.size(), bt.tree.m_root->level + 1);

    // Run simulation tests
    vector<PrefixEntry> pfs = GetPfsLeaves(bt);
    // vector<PrefixEntry> pfs = GetPfsGreedy(bt, key_to_freq, 8000);

    run_original_prefix_lengths(pfs);

    // vector<int> sram_tables = {16, 18, 20, 24, 32, 40, 60, 62, 64};
    // run_sram(pfs, sram_tables);

    // vector<int> emlpm_tables = {0, 16, 18, 20, 24, 32, 40, 60, 62};
    // run_emlpm(pfs, emlpm_tables);

    return 0;
}
