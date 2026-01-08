#include <iostream>
#include <bits/stdc++.h>
#include "../include/types.h"
#include "../include/utils.h"
#include "../include/concise_tree.h"
#include "../include/get_cover.h"
using namespace std;

int main() {
    vector<tuple<KeyType, ValueType, long long>> dataset;
    readDatabase(dataset, "../../datasets/kvdatabase_3000000.dat");

    vector<pair<KeyType, ValueType>> dataset_without_freq;
    std::unordered_map<KeyType, long long> key_to_freq;
    for (const auto &tp : dataset) {
        dataset_without_freq.emplace_back(std::get<0>(tp), std::get<1>(tp));
        key_to_freq[std::get<0>(tp)] = std::get<2>(tp);
    }

    cout << dataset.size() << endl;

    bmap bt;
    bt.bulk_load(dataset_without_freq.begin(), dataset_without_freq.end());

    vector<int> plen_buckets(65);
    vector<ConciseNode> cnv;
    auto p = bt.tree.m_headleaf;
    int total = 0;
    while (p) {
        auto min_key = p->slotkey[0];
        auto max_key = p->slotkey[p->slotuse - 1];
        // printf("LEAF: min 0x%lx ~ max 0x%lx\n", min_key, max_key);
        ConciseNode cn(min_key, max_key, p->slotuse, p);
        cnv.push_back(cn);
        // auto pc = GetCover(min_key, max_key).getResult();
        // for (auto cover : pc) {
        //     // printf("%lx, %d\n", cover.first, cover.second);
        //     plen_buckets[cover.second]++;
        //     total++;
        // }
        p = p->nextleaf;
    }

    filterPrefixCover(bt, cnv);
    for (auto cleaf : cnv) {
        for (auto pc : cleaf.prefix_entries) {
            if (pc.offload_flag) {
                plen_buckets[pc.prefix_length]++;
                total++;
            }
        }
    }

    for (int i = 0; i < 65; i++) {
        double ratio = (double)plen_buckets[i] / total;
        printf("%d\t%d\n", i, plen_buckets[i]);
    }
    return 0;
}