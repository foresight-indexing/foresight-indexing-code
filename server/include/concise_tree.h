#pragma once

#include "types.h"
#include "utils.h"
#include "get_cover.h"

#include <cassert>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <cstdint>
#include <chrono>

#include <mutex>
#include <condition_variable>
#include <atomic>

using std::cout;
using std::endl;
using std::fstream;
using std::ofstream;
using std::pair;
using std::string;
using std::unordered_map;
using std::unordered_set;
using std::vector;

struct PrefixEntry {
    KeyType prefix;
    int prefix_length;
    bool offload_flag;

    PrefixEntry(KeyType prefix_, int prefix_length_, bool offload_flag_ = false)
        : prefix(prefix_), prefix_length(prefix_length_), offload_flag(offload_flag_) {}
};

struct SolverData {
    // total freq in the node's subtree
    long long freq = 0;

    // the depth from the ancestor in the switch,
    // to mesure how much putting the node in the
    // switch can accelerate.
    int optimdepth = 0;

    // true if the node is in the switch
    bool offloaded = false;

    long long get_value() { return freq * optimdepth; }
};

int tot_ctree_nodes = 0;

class ConciseNode {
  public:
    KeyType minKey;
    KeyType maxKey;
    size_t keyNum;
    void *btree_node_ptr;
    vector<PrefixEntry> prefix_entries;

    int level;
    ConciseNode *parent;
    vector<ConciseNode *> children;
    SolverData solver_data;

    // The node that children splited into is temporarily saved there.
    // Will be inserted later.
    ConciseNode *insert_tmp;

    ConciseNode(KeyType min_, KeyType max_, size_t num_, void *ptr = nullptr, int level_ = 0,
                ConciseNode *parent_ = nullptr)
        : minKey(min_),
          maxKey(max_),
          keyNum(num_),
          btree_node_ptr(ptr),
          level(level_),
          parent(parent_) {
        buildCover();
        
        tot_ctree_nodes += 1;
    }

    bool isleaf() { return level == 0; }

    void set_solver_data(long long freq, int optimdepth, bool offloaded = false) {
        solver_data.freq = freq;
        solver_data.optimdepth = optimdepth;
        solver_data.offloaded = offloaded;
    }

    int numValidPrefix() {
        int res = 0;
        for (const PrefixEntry &entry : prefix_entries) {
            if (entry.offload_flag) res++;
        }
        return res;
    }

    /// @brief calculate the prefix cover of each node using the leafRes
    /// @param leafRes vector of ConciseNode
    /// @param results to store the results
    void buildCover() {
        auto pc = GetCover(minKey, maxKey).getResult();
        prefix_entries.clear();
        for (auto cover : pc) {
            prefix_entries.emplace_back(cover.first, cover.second, false);
        }
    }

    // 调用方式，n.filterOutEmptyPrefix(n.prefix_entries, 0);
    void filterOutEmptyPrefix(vector<PrefixEntry> &target, int &idx) {
        if (btree_node_ptr == nullptr) {
            cout << "filter out a null ptr" << endl;
            return;
        }
        if (idx >= target.size()) {
            return;
        }
        if (isleaf()) {
            bt_leaf_t *ptr = (bt_leaf_t *)(this->btree_node_ptr);
            for (idx; idx < target.size(); idx++) {
                PrefixEntry &entry = target[idx];
                // 如果已经是true了，直接continue，应该不会出现这种情况，但还是判断一下
                if (entry.offload_flag == true) {
                    continue;
                }
                KeyType prefix = entry.prefix;
                int prefix_length = entry.prefix_length;
                KeyType minV = prefix >> (64 - prefix_length) << (64 - prefix_length);
                KeyType maxV =
                    prefix_length == 64 ? minV : minV - 1 + (1ull << (64 - prefix_length));
                // TODO: maxV = minV - 1 + (1ull << (64 - prefix_length));
                // there is no key in [minV, maxV) if pos1 != pos2
                auto pos1 = std::lower_bound(ptr->slotkey, ptr->slotkey + ptr->slotuse, minV);
                auto pos2 = std::upper_bound(ptr->slotkey, ptr->slotkey + ptr->slotuse, maxV);
                entry.offload_flag = (pos1 != pos2);
                // 如果前缀对应的最小值已经比当前叶子结点的最大值还大，就break；
                if (minV > ptr->slotkey[ptr->slotuse - 1]) {
                    idx--;
                    break;
                }
            }
        } else {
            for (auto cd : this->children) {
                cd->filterOutEmptyPrefix(target, idx);
            }
        }
    }
};

class ConciseTree {
  public:
    ConciseTree() {}

    ConciseNode *root;
    unordered_map<KeyType, long long> key_to_freq;

    /// @brief tranverse the original b+tree and turn it into a concise tree
    /// @param bt reference to the b+tree
    void traverse_tree(bmap &bt) {
        bt.tree.concisetree = this;
        traverse_node(bt.tree.m_root, 0, root);
    }

  private:
    /// @brief tranverse the original b+tree nodes recursively
    /// @param node pointer to a node in the original b+tree
    /// @param out_cnode produced concise node
    /// @returns cover range (a pair containing the minimum and the maximum key) of current node
    pair<KeyType, KeyType> traverse_node(bt_node_t *node, int depth, ConciseNode *&out_cnode) {
        if (node->isleafnode()) {
            bt_leaf_t *ptr = (bt_leaf_t *)node;
            auto slotuse = node->slotuse;
            KeyType key_min = ptr->slotkey[0];
            KeyType key_max = ptr->slotkey[slotuse - 1];

            long long leaf_freq = 0;
            for (int i = 0; i < ptr->slotuse; i++) {
                leaf_freq += key_to_freq.at(ptr->slotkey[i]);
            }

            out_cnode = new ConciseNode(key_min, key_max, slotuse, (void *)ptr, 0, nullptr);
            out_cnode->set_solver_data(leaf_freq, depth);

            node->concisenode = out_cnode;

            return std::make_pair(key_min, key_max);
        } else {
            bt_inner_t *ptr = (bt_inner_t *)node;
            auto slotuse = node->slotuse;

            vector<ConciseNode *> children_cnodes;
            vector<pair<KeyType, KeyType>> children_ranges;
            for (int i = 0; i < slotuse + 1; i++) {
                ConciseNode *child_cnode;
                auto child_range = traverse_node(ptr->childid[i], depth + 1, child_cnode);
                children_cnodes.push_back(child_cnode);
                children_ranges.push_back(child_range);
            }

            KeyType key_min = children_ranges.front().first;  // first child's min key
            KeyType key_max = children_ranges.back().second;  // last child's max key

            int level = ptr->childid[0]->level + 1;
            out_cnode = new ConciseNode(key_min, key_max, slotuse, (void *)ptr, level, nullptr);
            out_cnode->children = children_cnodes;  // TODO: avoid vector copy

            node->concisenode = out_cnode;

            int children_freq = 0;
            for (auto &child : out_cnode->children) {  // TODO: avoid multiple loops
                child->parent = out_cnode;
                children_freq += child->solver_data.freq;
            }
            out_cnode->set_solver_data(children_freq, depth);

            return std::make_pair(key_min, key_max);
        }
    }

  public:
    long long valtot = 0;
    size_t offloadedtot = 0;
    unordered_set<ConciseNode *> offloaded_nodes;

    ConciseNode *maxval(ConciseNode *now) {
        if (now->solver_data.offloaded)
            now->solver_data.optimdepth = 0;
        else
            now->solver_data.optimdepth = now->parent ? now->parent->solver_data.optimdepth + 1 : 0;

        ConciseNode *maxnode = now;
        if (now->isleaf()) return maxnode;

        ConciseNode *inner = now;
        for (auto child : inner->children) {
            ConciseNode *childmax = maxval(child);
            if (childmax->solver_data.get_value() > maxnode->solver_data.get_value()) {
                maxnode = childmax;
            }
        }
        return maxnode;
    }

    // offload a node to switch and update the tree
    void offload(ConciseNode *now) {
        valtot += now->solver_data.get_value();
        now->solver_data.offloaded = true;
        now->solver_data.optimdepth = 0;
        offloaded_nodes.insert(now);

        // upward update
        ConciseNode *next = now->parent;
        while (next) {
            next->solver_data.freq -= now->solver_data.freq;
            if (next->solver_data.offloaded) break;
            next = next->parent;
        }

        offloadedtot += 1;
    }

    void reload(ConciseNode *now) {
        now->solver_data.offloaded = false;
        now->solver_data.optimdepth = now->parent ? now->parent->solver_data.optimdepth + 1 : 0;
        offloaded_nodes.erase(now);

        // upward update
        ConciseNode *next = now->parent;
        while (next) {
            next->solver_data.freq += now->solver_data.freq;
            if (next->solver_data.offloaded) break;
            next = next->parent;
        }

        valtot -= now->solver_data.get_value();
        offloadedtot -= 1;
    }

    void reloadanc(ConciseNode *now) {
        ConciseNode *next = now->parent;
        while (next) {
            if (next->solver_data.offloaded) {
                reload(next);
                break;
            }
            next = next->parent;
        }
    }

    // YCSBC timer
    template <typename T>
    class Timer {
    public:
        void Start() {
            time_ = Clock::now();
        }

        T End() {
            Duration span;
            Clock::time_point t = Clock::now();
            span = std::chrono::duration_cast<Duration>(t - time_);
            return span.count();
        }

    private:
        typedef std::chrono::high_resolution_clock Clock;
        typedef std::chrono::duration<T> Duration;

        Clock::time_point time_;
    };

    long long solve_greedy(int M) {
        if (root->solver_data.offloaded) reload(root);

        printf("try to offload %d nodes\n", M);

        Timer<double> timer;
        timer.Start();

        if (M == 0) return valtot;

        int output_size = 6;
        int output_nodes[]{100, 200, 400, 800, 1600, 3200, 6400};
        bool reached[]{false, false, false, false, false, false};

        while (offloadedtot < M - 1) {
            /* if (offloadedtot % 100 == 0) 
                printf("offloads %lu / %d\n", offloadedtot, M - 1); */

            for (int i = 0; i < output_size; i++) {
                if(offloadedtot >= output_nodes[i] && !reached[i]) {
                    printf("Offload %d:\n", output_nodes[i]);
                    calculate_AMA();
                    reached[i] = true;
                }
            }
            
            ConciseNode *maxnode = maxval(root);
            if (maxnode->solver_data.offloaded) break;
            offload(maxnode);
            reloadanc(maxnode);
        }

        if (!root->solver_data.offloaded) {
            offload(root);
        }

        printf("Offload %d:\n", M);
        calculate_AMA();

        double duration = timer.End();
        printf("Solver done in %lf s\n", duration);

        test();

        return valtot;
    }

    void calculate_AMA() {
        uint64_t tot_mem_acc = 0;
        uint64_t tot_freq = 0;
        ctree_foreach(root, [&](ConciseNode *now) {
            if (now->level != 0) return;
            tot_mem_acc += now->solver_data.freq * (now->solver_data.optimdepth + 1);
            tot_freq += now->solver_data.freq;
        });
        
        printf("------------------ Avg Memory Access ------------------\n");
        printf("avg mem acc before = %lf\n", (double)root->level + 1);
        printf("avg mem acc after = %lf\n", (double)tot_mem_acc / tot_freq);
    }

    void test() {
        std::vector<int> node_counts = std::vector<int>(root->level + 1);
        std::vector<int> lpm_counts = std::vector<int>(root->level + 1);
        std::vector<int> valid_lpm_counts = std::vector<int>(root->level + 1);
        std::vector<std::map<int, int>> map_lpm_nodes = std::vector<std::map<int, int>>(root->level + 1);
        std::vector<std::map<int, int>> map_valid_lpm_nodes = std::vector<std::map<int, int>>(root->level + 1);
        
        ctree_foreach(root, [&](ConciseNode *now) {
            node_counts[now->level] += 1;
            lpm_counts[now->level] += now->prefix_entries.size();
            std::vector<PrefixEntry> temp_entries(now->prefix_entries);

            int idx = 0;
            now->filterOutEmptyPrefix(temp_entries, idx);
            int valid_prefix_num = 0;
            for (auto &entry: temp_entries)
                if (entry.offload_flag) valid_prefix_num += 1;
            
            valid_lpm_counts[now->level] += valid_prefix_num;

            if(map_lpm_nodes[now->level].count(now->prefix_entries.size()) == 0)
                map_lpm_nodes[now->level][now->prefix_entries.size()] = 1;
            else 
                map_lpm_nodes[now->level][now->prefix_entries.size()] += 1;

            if(map_valid_lpm_nodes[now->level].count(valid_prefix_num) == 0)
                map_valid_lpm_nodes[now->level][valid_prefix_num] = 1;
            else 
                map_valid_lpm_nodes[now->level][valid_prefix_num] += 1;
        });

        printf("------------------ LPM Distribution ------------------\n");
        for (int i = 0; i < node_counts.size(); i++) {
            printf("level %d, %d nodes, tot lpm %d, avg %lf\n", i, node_counts[i], lpm_counts[i], (double)lpm_counts[i] / node_counts[i]);
            for (auto entry : map_lpm_nodes[i]) {
                printf("[%d: %d] ", entry.first, entry.second);
            }
            printf("\n");
        }

        printf("------------------ Valid LPM Distribution ------------------\n");
        for (int i = 0; i < node_counts.size(); i++) {
            printf("level %d, %d nodes, tot lpm %d, avg %lf\n", i, node_counts[i], valid_lpm_counts[i], (double)valid_lpm_counts[i] / node_counts[i]);
            for (auto entry : map_valid_lpm_nodes[i]) {
                printf("[%d: %d] ", entry.first, entry.second);
            }
            printf("\n");
        }

        printf("------------------ Offload Nodes Distribution ------------------\n");
        std::vector<int> counts(root->level + 1);
        for (auto node : offloaded_nodes) {
            counts[node->level] += 1;
        }

        for (int i = 0; i < root->level + 1; i++) {
            printf("level %d, count %d\n", i, counts[i]);
        }

        
        uint64_t tot_mem_acc = 0;
        uint64_t tot_freq = 0;
        ctree_foreach(root, [&](ConciseNode *now) {
            if (now->level != 0) return;
            tot_mem_acc += now->solver_data.freq * (now->solver_data.optimdepth + 1);
            tot_freq += now->solver_data.freq;
        });
         
        printf("------------------------------------------------------\n");
    }

    void ctree_foreach(ConciseNode *now, std::function<void(ConciseNode *)> func) {
        func(now);
        if (now->level == 0) return;
        for (auto next : now->children) {
            ctree_foreach(next, func);
        }
    }

    // Insert the splited node after the key at pos.
    /*
        key_0 key_1 ... key_pos ... key_keyNum-1
        /    |     |    |      |    |         \
                            insert
                            there
    */
    void ctree_insert_one(ConciseNode *now, unsigned int pos) {
        now->keyNum += 1;

        if (now->level > 0) {
            now->children.insert(now->children.begin() + pos + 1, now->insert_tmp);
            now->insert_tmp->parent = now;
        }

        ctree_update_key(now);
    }

    // Split the concise node and return the new node.
    ConciseNode *ctree_split(ConciseNode *now, bt_node_t *newnode, unsigned int mid) {
        size_t new_keynum = now->isleaf() ? now->keyNum - mid : now->keyNum - (mid + 1);
        ConciseNode *newcnode = new ConciseNode(0, 0, new_keynum, newnode, now->level, now->parent);

        if (now->level > 0) {
            newcnode->children.insert(newcnode->children.begin(), now->children.begin() + mid + 1,
                                      now->children.end());
            now->children.erase(now->children.begin() + mid + 1, now->children.end());

            for (auto child : newcnode->children) child->parent = newcnode;
        }

        newcnode->insert_tmp = now->insert_tmp;

        now->keyNum = mid;

        if (now->parent) now->parent->insert_tmp = newcnode;

        ctree_update_key(now);
        ctree_update_key(newcnode);

        return newcnode;
    }

    // Erase the child before the key at pos and the key itself.
    /*
        key_0 key_1 ... key_pos ... key_keyNum-1
        /    |     |    |      |    |         \
                      erase
                      there
    */
    void ctree_erase_one(ConciseNode *now, unsigned int pos) {
        now->keyNum -= 1;

        if (now->level > 0) {
            ConciseNode *child = now->children[pos];
            now->children.erase(now->children.begin() + pos);
            delete child;
        }

        ctree_update_key(now);
    }

    void ctree_merge(ConciseNode *left, ConciseNode *right) {
        if (left->level > 0) {
            left->keyNum += right->keyNum + 1;
            left->children.insert(left->children.end(), right->children.begin(),
                                  right->children.end());

            for (auto child : left->children) child->parent = left;
        } else
            left->keyNum += right->keyNum;

        ctree_update_key(left);
    }

    // from right to left
    void ctree_shift_left(ConciseNode *left, ConciseNode *right, unsigned int shiftnum) {
        left->keyNum += shiftnum;
        right->keyNum -= shiftnum;

        if (left->level > 0) {
            left->children.insert(left->children.end(), right->children.begin(),
                                  right->children.begin() + shiftnum);
            right->children.erase(right->children.begin(), right->children.begin() + shiftnum);

            for (auto child : left->children) child->parent = left;
        }

        ctree_update_key(left);
        ctree_update_key(right);
        while (left->parent && left->parent != right->parent) {
            ctree_update_key(left->parent);
            ctree_update_key(right->parent);
            left = left->parent;
            right = right->parent;
        }
    }

    // from left to right
    void ctree_shift_right(ConciseNode *left, ConciseNode *right, unsigned int shiftnum) {
        left->keyNum -= shiftnum;
        right->keyNum += shiftnum;

        if (left->level > 0) {
            right->children.insert(right->children.begin(), left->children.end() - shiftnum,
                                   left->children.end());
            left->children.erase(left->children.end() - shiftnum, left->children.end());

            for (auto child : right->children) child->parent = right;
        }

        ctree_update_key(left);
        ctree_update_key(right);
        while (left->parent && left->parent != right->parent) {
            ctree_update_key(left->parent);
            ctree_update_key(right->parent);
            left = left->parent;
            right = right->parent;
        }
    }

    void ctree_root_up(bt_node_t *newroot, ConciseNode *right) {
        ConciseNode *newcroot = new ConciseNode(0, 0, 1, newroot, root->level + 1);

        newroot->concisenode = newcroot;

        newcroot->children.push_back(root);
        newcroot->children.push_back(right);

        root->parent = newcroot;
        right->parent = newcroot;

        root = newcroot;

        ctree_update_key(root);
    }

    void ctree_root_down() {
        ConciseNode *oldcroot = root;
        root = root->children[0];
        root->parent = nullptr;
        delete oldcroot;
    }

    // variables and functions for dynamic update
    std::mutex update_lock;
    std::condition_variable update_cv;
    int prev_info = 0;

    struct CtreeUpdateInfo {
        vector<ConciseNode> delete_cnodes;       // Copies of old nodes to be deleted
        vector<ConciseNode *> reoffload_cnodes;  // Nodes to offload
        unordered_set<void *> invalid_ptrs;

        std::atomic<bool> task_done;
    } update_info[2];
    int curr_info = 0;

    inline vector<ConciseNode> &get_curr_delete_cnodes() {
        return update_info[curr_info].delete_cnodes;
    }

    inline vector<ConciseNode *> &get_curr_reoffload_cnodes() {
        return update_info[curr_info].reoffload_cnodes;
    }

    inline unordered_set<void *> &get_curr_invalid_ptrs() {
        return update_info[curr_info].invalid_ptrs;
    }

    inline bool check_valid_ptr(void *ptr) {
        return update_info[0].invalid_ptrs.find(ptr) == update_info[0].invalid_ptrs.end() 
            && update_info[1].invalid_ptrs.find(ptr) == update_info[1].invalid_ptrs.end();
    }

    const static size_t SCHEDULING_THRESHOLD = 50;

    inline void try_scheduling() {
        // printf("curr: %d, invalid prts size: %zu, %zu\n", curr_info, update_info[0].invalid_ptrs.size(), update_info[1].invalid_ptrs.size());
        if ((update_info[curr_info ^ 1].task_done || update_info[curr_info ^ 1].invalid_ptrs.size() == 0)  // Old task done
             && get_curr_invalid_ptrs().size() > SCHEDULING_THRESHOLD) { // New task existed
            // scheduling

            printf("try scheduling, curr %d, del size = %zu, re size = %zu, invalid ptr size = %zu\n", curr_info, 
                get_curr_delete_cnodes().size(), get_curr_reoffload_cnodes().size(), get_curr_invalid_ptrs().size());
            prev_info = curr_info;
            update_cv.notify_all();

            update_info[curr_info ^ 1].delete_cnodes.clear();
            update_info[curr_info ^ 1].reoffload_cnodes.clear();
            update_info[curr_info ^ 1].invalid_ptrs.clear();
            update_info[curr_info ^ 1].task_done = false;

            curr_info ^= 1;
        }
    }

    void ctree_update_erase(ConciseNode *now) {
        if (!now->solver_data.offloaded) return;
        get_curr_invalid_ptrs().insert(now->btree_node_ptr);
        // return;
        get_curr_delete_cnodes().push_back(ConciseNode(*now));
    }

    void ctree_update_key(ConciseNode *now) {
        ConciseNode old = *now;

        if (!now->isleaf())  // inner node
        {
            if (!now->children.empty()) {
                now->minKey = now->children.front()->minKey;
                now->maxKey = now->children.back()->maxKey;
            }
        } else  // leaf node
        {
            bt_leaf_t *leaf = static_cast<bt_leaf_t *>(now->btree_node_ptr);
            now->minKey = leaf->slotkey[0];
            now->maxKey = leaf->slotkey[leaf->slotuse - 1];
        }

        // Re-offload an offloaded node if its key range is updated
        if (old.solver_data.offloaded && (old.minKey != 0 && old.maxKey != 0) &&
            (old.minKey != now->minKey || old.maxKey != now->maxKey)) {
                
            get_curr_invalid_ptrs().insert(now->btree_node_ptr);
            // return;

            now->buildCover();  // Update cover range
            get_curr_delete_cnodes().push_back(old);
            get_curr_reoffload_cnodes().push_back(now);
        }
    }

    void traverse_check(ConciseNode *now) {
        bt_node_t *node = (bt_node_t *)now->btree_node_ptr;
        assert(node && node->concisenode == now);

        if (now->level > 0) {
            bt_inner_t *inner = static_cast<bt_inner_t *>(node);

            assert(inner->slotuse == now->keyNum);

            for (auto child : now->children) traverse_check(child);
        } else {
            bt_leaf_t *leaf = static_cast<bt_leaf_t *>(node);
            assert(leaf->slotuse == now->keyNum);
        }
    }

    void ctree_check() {
        fflush(stdout);
        traverse_check(root);
    }

    void traverse_print(ConciseNode *now, unsigned short depth) {
        for (int i = 0; i < depth; i++) printf("  ");
        printf("node 0x%lx level %d keyNum %lu => btree node 0x%lx\n", (unsigned long)now, now->level, now->keyNum,
                (unsigned long)now->btree_node_ptr);
        if (now->level > 0)
            for (auto child : now->children) traverse_print(child, depth + 1);
    }

    void ctree_print() { traverse_print(root, 0); }
};

/// @brief filter the prefix which covers no keys
/// @param bt ref to b+tree which is used to access the slot keys
/// @param concise_leaves concise leaves
void filterPrefixCover(bmap &bt, vector<ConciseNode> &concise_leaves) {
    for (ConciseNode &cleaf : concise_leaves) {
        bt_leaf_t *ptr = (bt_leaf_t *)cleaf.btree_node_ptr;
        auto numPrefix = cleaf.prefix_entries.size();
        for (PrefixEntry &entry : cleaf.prefix_entries) {
            KeyType prefix = entry.prefix;
            int prefix_length = entry.prefix_length;
            KeyType minV = prefix >> (64 - prefix_length) << (64 - prefix_length);
            KeyType maxV = prefix_length == 64 ? minV : minV - 1 + (1ull << (64 - prefix_length));
            // TODO: maxV = minV - 1 + (1ull << (64 - prefix_length));

            // there is no key in [minV, maxV) if pos1 != pos2
            auto pos1 = std::lower_bound(ptr->slotkey, ptr->slotkey + ptr->slotuse, minV);
            auto pos2 = std::upper_bound(ptr->slotkey, ptr->slotkey + ptr->slotuse, maxV);
            entry.offload_flag = (pos1 != pos2);
        }
    }
}

void offload_all_prefixes(unordered_set<ConciseNode *> &cnodes) {
    for (ConciseNode *cn : cnodes) {
        for (PrefixEntry &pf : cn->prefix_entries) {
            pf.offload_flag = true;
        }
    }
}

void validQueryUsingPtr(const vector<pair<KeyType, ValueType>> &dataset, bmap &bt,
                        const vector<ConciseNode> &offloading_nodes) {
    int cnt = 0;
    for (int i = 0; i < dataset.size(); i++) {
        KeyType key = dataset[i].first;
        ValueType value = dataset[i].second;
        ValueType value1 = bt[key];

        void *ptr = nullptr;
        for (const ConciseNode &c_node : offloading_nodes) {
            if (key >= c_node.minKey && key <= c_node.maxKey) {
                ptr = c_node.btree_node_ptr;
                break;
            }
        }
        ValueType value2 = bt.query_from_ptr(key, ptr);

        printf("key=%lu, real_value=%lu, operator[]=%lu, query_from_ptr=%lu, ptr=%p\n", key, value,
               value1, value2, ptr);
        if (value1 != value2) cnt++;
    }
    if (cnt == 0) {
        cout << "Validation finish: No error" << endl;
    } else {
        cout << "Error number = " << cnt << endl;
    }
}
