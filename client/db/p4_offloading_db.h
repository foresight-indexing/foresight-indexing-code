#ifndef YCSB_C_P4_OFFLOADING_DB_H_
#define YCSB_C_P4_OFFLOADING_DB_H_

#include "core/db.h"
#include "driver.h"

#include <bits/stdint-uintn.h>
#include <iostream>
#include <string>
#include <vector> 
#include <mutex>

namespace ycsbc {

class P4OffloadingDB : public DB {
    
public:

    struct __attribute__((packed)) KVPHeader {
        uint8_t opcode;
        uint8_t rescode;
        uint64_t key;
        uint64_t value;
        uint64_t pointer;
    };

    P4OffloadingDB(int nb_threads = 1);
    ~P4OffloadingDB();

    void Init();
    void Close();

    int ReadNumKey(uint64_t key);
    int InsertNumKey(uint64_t key, uint64_t value);
    int Read(const std::string &table, const std::string &key,
             const std::vector<std::string> *fields,
             std::vector<KVPair> &result);
    int Scan(const std::string &table, const std::string &key,
             int len, const std::vector<std::string> *fields,
             std::vector<std::vector<KVPair>> &result);
    int Update(const std::string &table, const std::string &key,
               std::vector<KVPair> &values);
    int Insert(const std::string &table, const std::string &key,
               std::vector<KVPair> &values);
    int Delete(const std::string &table, const std::string &key);

private:

    dpdk_driver driver;
    std::mutex mutex_;
    int init_count = 0;

    KVPHeader **batches;
    uint16_t *batch_sizes;

    std::map<std::thread::id, uint16_t> map_batch_id;
    uint16_t get_batch_id();
    
    void execute_batch(KVPHeader *batch, uint16_t batch_size);
};

}

#endif