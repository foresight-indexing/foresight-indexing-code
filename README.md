# foresight-indexing-code

## Preparation

The tests are conducted on a simple topology where two DPDK servers are connected to the same Tofino switch. One DPDK server acts as the client and the other as the server. Ensure that the management NICs of all three machines are mutually reachable. This repository needs to be cloned on all three devices. Before compiling, complete the following preparation steps:

### On the server used as the client
- Add the NIC connected to Tofino into the network namespace `ns1`.
- Configure SSH so that the client `root` user can log in directly to the server `root` user.
- In `foresight-indexing/client/args.bash`, set the `REMOTE_SERVER` variable to the server's management NIC IP, and set the `REMOTE_DIR` variable to the repository path on the server.
- Adjust the contents of `Client::DoTransaction()` in `foresight-indexing/client/core/client.h` according to your testing needs; see the comments for details.

### On the server used as the server
- Modify line 225 in `foresight-indexing/agent/agent.py` to the Tofino control-plane IP and the P4Runtime port.
- In `foresight-indexing/server/start_server_and_wait.bash`, modify the DPDK runtime parameter `-l` on line 18 to the lcores you want to use, and modify `-a` to the PCI address corresponding to the NIC.

## Compiling

### Client

The client of this project is implemented with YCSB-C. We modified YCSB-C to improve the performance of reading integer-type keys and to support sending request packets via DPDK. The host acting as the client needs to have DPDK installed. Run `make` in the `foresight-indexing-code/client` directory to build the client.

### Server

The server of this project is implemented as a DPDK program based on stx-btree. The host acting as the server needs to have DPDK installed, as well as the gRPC libraries and Protobuf for C++ and Python. Under `foresight-indexing-code/server`, run

```shell
mkdir build
cd build
cmake ..
make -Bj
```

to compile the server.

### Agent

During testing, the Agent runs on the same host as the server. The Agent is implemented as a Python gRPC program.

### Tofino

On the Tofino switch, run the following under `foresight-indexing-code/switch`:

```shell
. /root/set_sde.bash 
./p4_build.sh kvp_cache_tcam
```

to compile the Tofino pipeline program.

## Running the test

On the Tofino switch, run

```shell
. /root/set_sde.bash 
. /root/run_switchd.sh -p kvp_cache_tcam
```

then enter ucli and configure the forwarding table entries.

On the client, run `run_once.bash` to start the experiment.