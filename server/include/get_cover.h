#pragma once

#include "types.h"
#include "utils.h"

#include <cstdint>
#include <vector>
#include <iostream>
#include <cassert>

/// @brief calculate the common prefix length of two numbers
/// @param a para 1
/// @param b para 2
/// @return the length of common prefix of uint64 a and b
int calCommonPrefixLen(uint64_t a, uint64_t b) {
    int res = 0;
    for (int i = 63; i >= 0; --i) {
        if ((a >> i) ^ (b >> i)) {
            break;
        } else {
            ++res;
        }
    }
    return res;
}

class GetCover {
  public:
    std::vector<std::pair<KeyType, uint64_t>> prefixCover;
    uint64_t L;
    uint64_t R;

    GetCover(uint64_t l, uint64_t r);
    void build(uint64_t commonPrefix, uint64_t prefixLen, uint64_t curL, uint64_t curR);
    std::vector<std::pair<KeyType, uint64_t>> getResult();
};

GetCover::GetCover(uint64_t l, uint64_t r) : L(l), R(r) {
    if (L > R) {
        std::cerr << "Invalid input in GetCover" << std::endl;
    }

    // 找一下最近的公共祖先
    int len = calCommonPrefixLen(L, R);
    if (len == 0) {
        assert((L >> 63) != (R >> 63));
    } else if (len == 64) {
        assert(L == R);
    } else {
        assert(L >> (64 - len) == R >> (64 - len));
        assert(L >> (63 - len) != R >> (63 - len));
    }
    uint64_t commonPrefix =
        len == 0 ? 0ULL : (L & (0xffffffffffffffff >> (64 - len) << (64 - len)));
    build(commonPrefix, len, L, R);
}

void GetCover::build(uint64_t commonPrefix, uint64_t prefixLen, uint64_t curL, uint64_t curR) {
    // cout << "IN func build" << endl;
    // cout << prefixLen << endl;
    assert(prefixLen <= 64);
    uint64_t minV = commonPrefix;
    uint64_t maxV;
    if (prefixLen != 0) {
        maxV = commonPrefix - 1ULL + (1ULL << (64 - prefixLen));
    } else {
        maxV = 0xffffffffffffffff;
    }

    //
    if (curL <= minV && maxV <= curR) {
        this->prefixCover.emplace_back(commonPrefix, prefixLen);
        return;
    }

    // average of minV and maxV
    auto mid = (minV >> 1) + (maxV >> 1) + (minV & maxV & 1ULL);
    if (mid >= curL) {
        build(commonPrefix, prefixLen + 1, curL, curR);
    }
    if (mid < curR) {
        build(mid + 1, prefixLen + 1, curL, curR);
    }
}

std::vector<std::pair<KeyType, uint64_t>> GetCover::getResult() {
    std::sort(this->prefixCover.begin(), this->prefixCover.end());
    return this->prefixCover;
}
