#pragma once

#include "stx/btree_map.h"
#include "types.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include <cstdint>
#include <set>
#include <string>
#include <algorithm>
#include <random>
#include <sys/stat.h>

using std::cout;
using std::endl;
using std::fstream;
using std::ofstream;
using std::pair;
using std::string;
using std::tuple;
using std::vector;

/// @brief largest power of 2 that <= x
/// @param x
/// @return the biggest number which is power of 2 and <= parameter x
uint64_t lgstPowerOf2(uint64_t x) {
    if (x == 0) {
        return 0;
    }
    x |= (x >> 1);
    x |= (x >> 2);
    x |= (x >> 3);
    x |= (x >> 8);
    x |= (x >> 32);
    return (x & ~(x >> 1));
}

void printPrefix(uint64_t prefix, int prefixLen, bool offload_flag = false) {
    uint64_t minV = prefix >> (64 - prefixLen) << (64 - prefixLen);
    uint64_t maxV = prefix - 1 + (1ull << (64 - prefixLen));
    printf("%lu, %d, [0x%016lX, 0x%016lX], offload_flag=%d\n", prefix, prefixLen, minV, maxV,
           offload_flag);
}

void readDatabase(vector<tuple<KeyType, ValueType, long long>> &data, string filepath) {
    printf("Reading database from file %s\n", filepath.c_str());
    data.clear();
    struct stat statbuf;
    if (stat(filepath.c_str(), &statbuf) != 0) {
        fprintf(stderr, "Database file %s not exist\n", filepath.c_str());
        exit(-1);
    }
    size_t filesize = statbuf.st_size;
    if (filesize % (sizeof(KeyType) + sizeof(ValueType) + 8) != 0) {
        fprintf(stderr, "Bad database file, filesize = %zu\n", filesize);
        exit(-1);
    }

    size_t count = filesize / (sizeof(KeyType) + sizeof(ValueType) + 8);
    KeyType key;
    ValueType value;
    long long freq;
    std::ifstream fin(filepath, std::ios::binary);
    if (!fin) {
        fprintf(stderr, "Open file %s failed\n", filepath.c_str());
        exit(-1);
    }
    while (count--) {
        fin.read((char *)&key, sizeof(key));
        fin.read((char *)&value, sizeof(value));
        fin.read((char *)&freq, 8);
        data.emplace_back(key, value, freq);
    }
}
