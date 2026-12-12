#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file tests/tools/test_update_check_docs.sh
# @brief Documentation checks of the release check (feature update-check, ADR 0007).
#
# Usage: test_update_check_docs.sh
set -uo pipefail

harness_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly harness_dir
readonly repo_root="${harness_dir}/../.."

# update-check AC-8: README explains the check, that it contacts GitHub and how
# to switch it off; arc42 lists ADR 0007; CHANGELOG names the feature.
test_documentation()
{
    local needle
    for needle in 'Check for updates at start' 'api.github.com' 'once a day'; do
        if ! grep -qiF "${needle}" "${repo_root}/README.md"; then
            printf 'README does not mention "%s"\n' "${needle}" >&2
            return 1
        fi
    done
    if ! grep -q 'ADR 0007\|0007-update-check' "${repo_root}/docs/arc42.md"; then
        printf 'arc42 does not list ADR 0007\n' >&2
        return 1
    fi
    if ! grep -q 'update-check' "${repo_root}/CHANGELOG.md"; then
        printf 'CHANGELOG does not name update-check\n' >&2
        return 1
    fi
}

if test_documentation; then
    printf 'PASS test_documentation\n\n0 test(s) failed\n'
else
    printf 'FAIL test_documentation\n\n1 test(s) failed\n' >&2
    exit 1
fi
