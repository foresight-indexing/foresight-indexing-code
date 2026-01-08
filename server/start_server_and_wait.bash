set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

workspace_dir=$(realpath ${SCRIPT_DIR}/..)
echo "starting server on remote host..."

# agent
cd ${workspace_dir}/agent
nohup python3 agent.py &> ./agent.log &
echo $! > pid
echo "agent started on remote host"

# server
cd ${workspace_dir}/server/build
rm -f ./server_started
offload_nodes=$(cat ./offload_nodes)
nohup sudo ./server_main -l 11 -a 65:00.0 $* ./dataset_for_server.bin $offload_nodes localhost:50051 &> ./server.log &
echo $! > pid
while true; do
    if [ -f "server_started" ]; then
        break
    fi
    sleep 1
done
echo "server started on remote host"