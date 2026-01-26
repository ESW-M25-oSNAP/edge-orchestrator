#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${SCRIPT_DIR}"
DEFAULT_PROMPT_FILE="${REPO_ROOT}/prompt_list.txt"
PROMPT_FILE="${1:-$DEFAULT_PROMPT_FILE}"

# Default nodes
if [ $# -ge 2 ]; then
    shift
    NODE_INDICES=("$@")
else
    NODE_INDICES=(0 1 2)
fi

echo "Using prompt file: ${PROMPT_FILE}"
echo "Node indices: ${NODE_INDICES[*]}"

if [ ! -x "${REPO_ROOT}/setup_mesh_network.sh" ]; then
    echo "Error: ${REPO_ROOT}/setup_mesh_network.sh not found or not executable"
    exit 1
fi
if [ ! -x "${REPO_ROOT}/restart_mesh_nodes.sh" ]; then
    echo "Error: ${REPO_ROOT}/restart_mesh_nodes.sh not found or not executable"
    exit 1
fi

echo "\n=== Setting up mesh network ==="
cd "${REPO_ROOT}"
"${REPO_ROOT}/setup_mesh_network.sh"

echo "\n=== Restarting mesh network ==="
"${REPO_ROOT}/restart_mesh_nodes.sh"

cd "${REPO_ROOT}/build_system"
if [ ! -x "./build-tools/trigger_orchestrator" ]; then
    echo "\ntrigger_orchestrator not found, attempting to build..."
    if [ -x "./build_tools.sh" ]; then
        ./build_tools.sh || true
    fi
    if [ ! -x "./build-tools/trigger_orchestrator" ]; then
        echo "Error: ./build-tools/trigger_orchestrator not found or failed to build"
        exit 1
    fi
fi

if [ ! -f "$PROMPT_FILE" ]; then
    echo "Error: prompt file '$PROMPT_FILE' not found"
    exit 1
fi

PROMPTS=()
while IFS= read -r line || [ -n "$line" ]; do
    prompt="$line"
    if [[ -z "${prompt// }" ]] || [[ "$prompt" =~ ^# ]]; then
        continue
    fi
    PROMPTS+=("$prompt")
done < "$PROMPT_FILE"

if [ ${#PROMPTS[@]} -eq 0 ]; then
    echo "No prompts found in '$PROMPT_FILE'"
    exit 1
fi

echo "\n=== Triggering prompts on nodes ==="
for p_index in "${!PROMPTS[@]}"; do
    prompt_text="${PROMPTS[$p_index]}"
    echo "\n--- Prompt $((p_index+1))/${#PROMPTS[@]}: ${prompt_text} ---"

    for node in "${NODE_INDICES[@]}"; do
        echo "Node ${node} -> '${prompt_text}'"
        ./build-tools/trigger_orchestrator "$node" "$prompt_text"
        sleep 4
    done

    sleep 4
done

echo "\nAll prompts triggered on all nodes."