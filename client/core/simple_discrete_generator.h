//
//  discrete_generator.h
//  YCSB-C
//
//  Created by Jinglei Ren on 12/6/14.
//  Copyright (c) 2014 Jinglei Ren <jinglei@ren.systems>.
//

#ifndef YCSB_C_SIMPLE_DISCRETE_GENERATOR_H_
#define YCSB_C_SIMPLE_DISCRETE_GENERATOR_H_

#include "generator.h"

#include <atomic>
#include <cassert>
#include <mutex>
#include <vector>
#include "utils.h"

namespace ycsbc {

template <typename Value>
class SimpleDiscreteGenerator : public Generator<Value> {
 public:
  SimpleDiscreteGenerator() : sum_(0) { }
  void AddValue(Value value, uint64_t weight);

  Value Next();
  Value Last() { return values_.front().first; }

 private:
  std::vector<std::pair<Value, uint64_t>> values_;
  uint64_t sum_;
  std::mutex mutex_;

  std::default_random_engine generator;
  std::uniform_int_distribution<uint64_t> uniform;
};

template <typename Value>
inline void SimpleDiscreteGenerator<Value>::AddValue(Value value, uint64_t weight) {
  values_.push_back(std::make_pair(value, weight));
  sum_ += weight;
  uniform = std::uniform_int_distribution<uint64_t>(0, sum_ - 1);
}

template <typename Value>
inline Value SimpleDiscreteGenerator<Value>::Next() {
  uint64_t chooser = uniform(generator);
  
  for (auto p = values_.cbegin(); p != values_.cend(); ++p) {
    if (chooser < p->second) 
      return p->first;
    chooser -= p->second;
  }
  
  assert(false);
  return values_.front().first;
}

} // ycsbc

#endif // YCSB_C_DISCRETE_GENERATOR_H_
