# Source from the repo root: `. tools/env.sh`
# Puts the project-local toolchain (local/tools/, see docs/TOOLCHAIN.md) on PATH.
_root="$(cd "$(dirname "${BASH_SOURCE[0]:-${(%):-%x}}")/.." && pwd)"
export VITASDK="$_root/local/tools/vitasdk"
export GHIDRA_INSTALL_DIR="$_root/local/tools/ghidra_12.1_PUBLIC"
export JAVA_HOME="/opt/homebrew/opt/openjdk@21/libexec/openjdk.jdk/Contents/Home"
export PATH="$VITASDK/bin:$_root/local/tools:$GHIDRA_INSTALL_DIR/support:$PATH"
unset _root
