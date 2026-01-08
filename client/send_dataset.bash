set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

source ${SCRIPT_DIR}/args.bash
scp dataset_for_server.bin ${REMOTE_SERVER}:${REMOTE_DIR}/server/build