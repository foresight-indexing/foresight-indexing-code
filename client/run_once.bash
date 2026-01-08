#!/bin/bash

source args.bash

remote_server=${REMOTE_SERVER}

if [ "$#" -ne 3 ]; then
    #echo "Usage: $0 <test_name> <workload> <offload_nodes>"
    test_name="offload_test_ins_no_offload"
    workload="1000000_0.99_insert"
    offload_nodes=0
else
    test_name=$1
    workload=$2
    offload_nodes=$3
fi

echo "running $test_name on workload $workload with $offload_nodes nodes offloaded"

remote_workspace_dir="${REMOTE_DIR}/server/build"
remote_log_dir="${remote_workspace_dir}/server.log"
remote_out_dir="${remote_workspace_dir}/out_${test_name}_${workload}"

out_dir="./out_${test_name}_${workload}"

mkdir -p ${out_dir}

sudo ssh ${remote_server} "mkdir -p ${remote_out_dir}"
sudo ssh ${remote_server} "echo ${offload_nodes} > ${remote_workspace_dir}/offload_nodes"

sudo ip netns exec ns1 ./ycsbc -db p4_offloading -P ./myworkloads/${workload}.spec 2> ${out_dir}/${offload_nodes}.out
sudo ssh ${remote_server} "cp ${remote_log_dir} ${remote_out_dir}/${offload_nodes}.out"