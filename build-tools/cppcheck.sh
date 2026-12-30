#!/usr/bin/env bash

set -euo pipefail

# Keep this in sync with the cppcheck job in .github/workflows/qa.yml.
# The PyPI wheel bundles a pinned upstream build: cppcheck-wheel 1.5.3 == 2.22.0.
if [[ -n "${CPPCHECK:-}" ]]; then
  read -r -a CPPCHECK_CMD <<< "${CPPCHECK}"
elif command -v uv >/dev/null 2>&1; then
  CPPCHECK_CMD=(uv tool run --from cppcheck==1.5.3 cppcheck)
else
  CPPCHECK_CMD=(cppcheck)
fi

echo "Cppcheck version: $("${CPPCHECK_CMD[@]}" --version)"

status=0
# -i skips the generated GLAD loader sources entirely; --suppress only hides
# findings but still analyzes them, which makes force+exhaustive runs hang.
# Suppress normalCheckLevelMaxBranches so the "limiting analysis of branches"
# info message does not trip --error-exitcode=1 (and avoid --check-level=
# exhaustive, which is pathologically slow on cppcheck 2.22.0 here).
"${CPPCHECK_CMD[@]}" \
    --enable=warning,style,performance,portability \
    --force \
    --std=c++20 \
    --quiet \
    --inline-suppr \
    --suppress=normalCheckLevelMaxBranches \
    -i src/fife/video/glcore/glad \
    --error-exitcode=1 \
    src/fife tests/core_tests > cppcheck.log 2> cppcheck_error.log || status=$?

echo "Cppcheck exit code: ${status} (details in cppcheck.log / cppcheck_error.log)"
exit "${status}"
