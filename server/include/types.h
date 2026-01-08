#pragma once

#include "stx/btree_map.h"

#ifndef BTREE_SLOTS
#define BTREE_SLOTS 10
#endif

using KeyType = uint64_t;
using ValueType = uint64_t;

class btree_map_traits : public stx::btree_default_map_traits<KeyType, ValueType> {
  public:
    static const bool selfverify = false;
    static const bool debug = false;
    static const int leafslots = BTREE_SLOTS;
    static const int innerslots = BTREE_SLOTS - 1;
};

using bmap = stx::btree_map<KeyType, ValueType, std::less<KeyType>, btree_map_traits>;
using bt_node_t = bmap::btree_impl::node;
using bt_inner_t = bmap::btree_impl::inner_node;
using bt_leaf_t = bmap::btree_impl::leaf_node;
