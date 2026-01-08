set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

source ${SCRIPT_DIR}/args.bash
ssh ${REMOTE_SERVER} "sudo bash ${REMOTE_DIR}/server/start_server_and_wait.bash"
