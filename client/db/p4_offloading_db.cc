#include "p4_offloading_db.h"
#include "driver.h"

#include <string>

#define KVP_OP_REPLY 0
#define KVP_OP_GET 1
#define KVP_OP_PUT 2
#define KVP_OP_DELETE 3
#define KVP_RES_SUCCESS 0
#define KVP_RES_FAILURE 1

#define MAX_BATCH_SIZE 10

namespace ycsbc {

P4OffloadingDB::P4OffloadingDB(int nb_threads) {  

    int argc = 7;
    char **argv;
    std::string *args;

    argv = new char *[argc];
    args = new std::string[argc];

    args[0] = "frontend";
    args[1] = "--file-prefix";
    args[2] = "frontend";
    args[3] = "-l";
    args[4] = "0-16";
    args[5] = "-a";
    args[6] = "0000:65:00.1";

    for (int i = 0; i < argc; i++) {
      argv[i] = (char *)args[i].c_str();
    }

    driver.init(argc, argv, nb_threads);

    batches = new KVPHeader*[nb_threads];
    batch_sizes = new uint16_t[nb_threads];

    printf("dpdk driver was initialized successfully.\n");
}

P4OffloadingDB::~P4OffloadingDB() {
    delete [] batches;
    delete [] batch_sizes;
}

void P4OffloadingDB::Init() {
    
    std::lock_guard<std::mutex> lock(mutex_);

    assert(map_batch_id.count(std::this_thread::get_id()) == 0);
    map_batch_id[std::this_thread::get_id()] = init_count;
    batches[init_count] = new KVPHeader[MAX_BATCH_SIZE];
    batch_sizes[init_count] = 0;
    ++init_count;

    driver.register_queue_id();
    driver.register_dest_port();

    if (init_count <= driver.nb_queues)
        driver.flow_init(driver.get_queue_id(), driver.get_dest_port());

    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(driver.get_dest_port() + 1, &cpuset);
    if (sched_setaffinity(0, sizeof(cpu_set_t), &cpuset) == -1) {
        printf("Warning: failed to bind %d-th thread to %d-th CPU core\n",
            driver.get_dest_port(), driver.get_dest_port() + 1);
    }

    printf("A new thread begins working.\n");
}

void P4OffloadingDB::Close() {
    uint16_t batch_id = get_batch_id();

    if (batch_sizes[batch_id] != 0) {
        execute_batch(batches[batch_id], batch_sizes[batch_id]);
    }

    delete [] batches[batch_id];
}

int P4OffloadingDB::ReadNumKey(uint64_t key) {
    uint16_t batch_id = get_batch_id();

    KVPHeader *batch = batches[batch_id];
    uint16_t &batch_size = batch_sizes[batch_id];

    KVPHeader *hdr = &batch[batch_size];
    memset(hdr, 0, sizeof(KVPHeader));

    hdr->opcode = KVP_OP_GET;
    hdr->key = rte_be_to_cpu_64(key);

    batch_size++;
    if (batch_size == MAX_BATCH_SIZE) {
        execute_batch(batch, batch_size);
        batch_size = 0;
    }

    return DB::kOK;
} 

int P4OffloadingDB::InsertNumKey(uint64_t key, uint64_t value) {
    uint16_t batch_id = get_batch_id();

    KVPHeader *batch = batches[batch_id];
    uint16_t &batch_size = batch_sizes[batch_id];

    KVPHeader *hdr = &batch[batch_size];
    memset(hdr, 0, sizeof(KVPHeader));

    hdr->opcode = KVP_OP_PUT;
    hdr->key = rte_be_to_cpu_64(key);
    hdr->value = rte_be_to_cpu_64(value);

    batch_size++;
    if (batch_size == MAX_BATCH_SIZE) {
        execute_batch(batch, batch_size);
        batch_size = 0;
    }

    return DB::kOK;
}

int P4OffloadingDB::Read(const std::string &table, const std::string &key,
                         const std::vector<std::string> *fields,
                         std::vector<KVPair> &result) {
    return DB::kOK;
}

int P4OffloadingDB::Scan(const std::string &table, const std::string &key,
                         int len, const std::vector<std::string> *fields,
                         std::vector<std::vector<KVPair>> &result) {

    return DB::kErrorNoData;
}

int P4OffloadingDB::Update(const std::string &table, const std::string &key,
                           std::vector<KVPair> &values) {
    return DB::kOK;
}

int P4OffloadingDB::Insert(const std::string &table, const std::string &key,
                           std::vector<KVPair> &values) {
    return DB::kOK;
}

int P4OffloadingDB::Delete(const std::string &table, const std::string &key) {
    return DB::kOK;
}

uint16_t P4OffloadingDB::get_batch_id() {
    return map_batch_id[std::this_thread::get_id()];
}

void P4OffloadingDB::execute_batch(KVPHeader *batch, uint16_t batch_size) {
    uint16_t queue_id = driver.get_queue_id();
    uint16_t dest_port = driver.get_dest_port();

    char *contexts[MAX_BATCH_SIZE];
    uint16_t recv_ports[MAX_BATCH_SIZE];
    unsigned sizes[MAX_BATCH_SIZE];

    for (uint16_t i = 0; i < batch_size; i++) {
        contexts[i] = (char *)&batch[i];
        sizes[i] = sizeof(KVPHeader);
    }
    
    uint16_t nb_tx = driver.send_multi(batch_size, contexts, sizes, dest_port, queue_id);

    if (nb_tx < batch_size) {
        printf("error: unsent packets %d\n", batch_size - nb_tx);
    }

    uint16_t nb_rx = 0;
    while(nb_rx < nb_tx) {
        nb_rx += driver.recv_multi(nb_tx - nb_rx, contexts + nb_rx, sizes + nb_rx, recv_ports + nb_rx, queue_id);
    }
}

}
