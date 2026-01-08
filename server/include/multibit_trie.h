// #pragma once
#include <iostream>
#include <set>
#include <vector>

using namespace std;

const uint64_t nonVal = -1;

class TrieNode {
  public:
    uint64_t value;
    int preLen;
    int numChilds;
    vector<TrieNode *> childs;
    // lazy allocation for vector childs
    bool allocated = false;
    TrieNode() : childs(), preLen(-1), value(nonVal) {}
    TrieNode(int _numChilds) : numChilds(_numChilds), childs(), preLen(-1), value(nonVal){};
    TrieNode(int _numChilds, int _len, uint64_t _value)
        : numChilds(_numChilds), childs(), preLen(_len), value(_value){};
    void allocChilds() {
        if (childs.size() != 0) {
            cout << "Cannot alloc childs for a node twice" << endl;
            exit(1);
        }
        allocated = true;
        childs.resize(numChilds, nullptr);
    }
};

class MultibitTrie {
  public:
    TrieNode *root;
    size_t numPrefix;
    int maxCut;
    vector<int> cuts;
    // 初始化列表生效的顺序与成员变量的生命顺序一致
    inline int getIdx(uint64_t preVal, int st, int ed) {
        return (preVal >> (64 - ed)) & ((1ull << (ed - st)) - 1);
    }
    MultibitTrie() : root(new TrieNode(256)), numPrefix(0), cuts(9) {
        int baseCut = 0;
        for (auto &cut : cuts) {
            cut = baseCut;
            baseCut += 8;
        }
    }
    MultibitTrie(vector<int> tgtCuts)
        : root(new TrieNode(1 << tgtCuts[1])), numPrefix(0), cuts(tgtCuts) {
        if (cuts[0] != 0 || cuts.back() != 64) {
            cout << "Target cuts should start with 0 and end with 64" << endl;
            exit(0);
        }
    }
    bool insertPrefix(uint64_t preVal, int preLen, uint64_t value) {
        printf("Insert prefix <0x%llx, %llu> with value = %llu\n", preVal, preLen, value);
        auto curNode = this->root;
        for (int i = 0; i < cuts.size(); ++i) {
            // 计算子节点的子节点值
            int nextLevelNodes = 0;
            if (i + 2 < cuts.size()) {
                nextLevelNodes = (1 << (cuts[i + 2] - cuts[i + 1]));
            }
            printf("%d, %d, %d, %d\n", cuts[i], cuts[i + 1], preLen, nextLevelNodes);
            // 判断是否要继续向下
            if (preLen > cuts[i] && preLen <= cuts[i + 1]) {
                int preIdx = getIdx(preVal, cuts[i], preLen);
                // printf("PreIDX === %d\n", preIdx);
                int remainLen = cuts[i + 1] - preLen;
                preIdx <<= remainLen;
                if (!curNode->allocated) {
                    curNode->allocChilds();
                }
                for (int i = 0; i < (1 << remainLen); i++) {
                    auto idx = preIdx + i;
                    if (curNode->childs[idx] == nullptr) {
                        curNode->childs[idx] = new TrieNode(nextLevelNodes, preLen, value);
                    } else {
                        if (preLen > curNode->childs[idx]->preLen) {
                            curNode->childs[idx]->preLen = preLen;
                            curNode->childs[idx]->value = value;
                        }
                    }
                }
                return true;
            } else {
                printf("%d, %d, %d\n", cuts[i], cuts[i + 1], preLen);
                int idx = getIdx(preVal, cuts[i], cuts[i + 1]);
                // printf("INDEX === %d\n", idx);
                if (!curNode->allocated) {
                    curNode->allocChilds();
                }
                if (curNode->childs[idx] == nullptr) {
                    // printf("Allocate new nodes with childs = %d\n", nextLevelNodes);
                    curNode->childs[idx] = new TrieNode(nextLevelNodes);
                }
                // printf("Hit exited nodes\n");
                curNode = curNode->childs[idx];
            }
        }
        numPrefix++;
        return true;
    }
    uint64_t queryKey(uint64_t preVal) {
        auto res = nonVal;
        auto curNode = this->root;
        for (int i = 0; i < cuts.size() - 1; i++) {
            // 计算子节点的idx
            res = curNode->value;
            int idx = getIdx(preVal, cuts[i], cuts[i + 1]);
            if (!curNode->allocated) return res;
            if (curNode->childs[idx] == nullptr) return res;
            curNode = curNode->childs[idx];
        }
        return res;
    }
    void print(TrieNode *cur, int idx, int indent) {
        if (cur == nullptr) return;
        string str(indent, ' ');
        if (indent == 0) cout << "Root Node" << endl;
        cout << str << "idx: " << idx << "\t";
        if (cur->value == nonVal) {
            cout << "internal node" << endl;
        } else {
            cout << cur->value << "\t" << cur->preLen << "\t" << cur->value << endl;
        }
        for (int i = 0; i < cur->childs.size(); i++) {
            auto c = cur->childs[i];
            print(c, i, indent + 1);
        }
    }
    bool existKey(uint64_t preVal, int preLen) {
        preVal = preVal >> (64 - preLen) << (64 - preLen);
        auto res = nonVal;
        auto curNode = this->root;
        for (int i = 0; i < cuts.size() - 1; i++) {
            // 计算子节点的idx
            res = curNode->value;
            int idx = getIdx(preVal, cuts[i], cuts[i + 1]);
            if (curNode->preLen == preLen) return true;
            if (!curNode->allocated) return false;
            if (curNode->childs[idx] == nullptr) return false;
            curNode = curNode->childs[idx];
        }
        return res;
    }
};
