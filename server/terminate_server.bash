set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

workspace_dir=$(realpath ${SCRIPT_DIR}/..)

# server
cd ${workspace_dir}/server/build
pgid=$(ps -o pgid= -p $(cat pid) | tr -d ' ')
sudo kill -- -$pgid
echo "server killed"

# agent
cd ${workspace_dir}/agent
pgid=$(ps -o pgid= -p $(cat pid) | tr -d ' ')
sudo kill -- -$pgid
echo "agent killed"