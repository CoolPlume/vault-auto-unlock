#!/usr/bin/env bash

set -euo pipefail

usage() {
  echo "usage: $0 <repository> <tag> <title> <target-sha> <notes-file> <asset>..." >&2
  exit 64
}

[[ $# -ge 6 ]] || usage

repository=$1
tag=$2
title=$3
target_sha=$4
notes_file=$5
shift 5
assets=("$@")

[[ -n "${GH_TOKEN:-}" ]] || {
  echo "GH_TOKEN is required (use the job-scoped github.token)." >&2
  exit 69
}
[[ -f "$notes_file" ]] || {
  echo "release notes were not found: $notes_file" >&2
  exit 66
}
[[ "$target_sha" =~ ^[0-9a-f]{40}$ ]] || {
  echo "target must be a full 40-character commit SHA." >&2
  exit 65
}

expected_names=()
for asset in "${assets[@]}"; do
  [[ -f "$asset" ]] || {
    echo "release asset was not found: $asset" >&2
    exit 66
  }
  expected_names+=("$(basename "$asset")")
done

if [[ $(printf '%s\n' "${expected_names[@]}" | sort -u | wc -l | tr -d ' ') -ne ${#assets[@]} ]]; then
  echo "release asset basenames must be unique." >&2
  exit 65
fi

if release_json=$(gh release view "$tag" \
  --repo "$repository" \
  --json isDraft,isPrerelease,tagName,targetCommitish,assets 2>/dev/null); then
  [[ $(jq -r '.isDraft' <<<"$release_json") == true ]] || {
    echo "refusing to modify a published release: $tag" >&2
    exit 77
  }
  [[ $(jq -r '.isPrerelease' <<<"$release_json") == false ]] || {
    echo "the canonical stable draft must not be a prerelease: $tag" >&2
    exit 65
  }
  [[ $(jq -r '.tagName' <<<"$release_json") == "$tag" ]] || {
    echo "the existing Draft Release tag does not match: $tag" >&2
    exit 65
  }
  [[ $(jq -r '.targetCommitish' <<<"$release_json") == "$target_sha" ]] || {
    echo "the existing Draft Release targets a different commit. Do not retarget it; preserve a redacted abandonment record and use the explicitly authorized Draft-abandonment/rebuild procedure." >&2
    exit 65
  }

  mapfile -t existing_names < <(jq -r '.assets[].name' <<<"$release_json" | sort)
  if ((${#existing_names[@]} != 0)); then
    echo "refusing to overwrite existing Draft assets. Preserve a redacted abandonment record and retire the unpublished Draft before rebuilding; asset bytes are immutable within a candidate." >&2
    exit 65
  fi
  mapfile -t sorted_expected < <(printf '%s\n' "${expected_names[@]}" | sort)
  for existing_name in "${existing_names[@]}"; do
    if ! printf '%s\n' "${sorted_expected[@]}" | grep -Fqx -- "$existing_name"; then
      echo "refusing to overwrite a Draft Release with an unexpected asset: $existing_name. Preserve a redacted abandonment record and use the explicitly authorized Draft-abandonment/rebuild procedure." >&2
      exit 65
    fi
  done

  gh release edit "$tag" \
    --repo "$repository" \
    --draft \
    --prerelease=false \
    --latest=false \
    --title "$title" \
    --notes-file "$notes_file" \
    --target "$target_sha"
else
  gh release create "$tag" \
    --repo "$repository" \
    --verify-tag \
    --draft \
    --latest=false \
    --title "$title" \
    --notes-file "$notes_file" \
    --target "$target_sha"
fi

gh release upload "$tag" "${assets[@]}" \
  --repo "$repository"

verified_json=$(gh release view "$tag" \
  --repo "$repository" \
  --json isDraft,isPrerelease,targetCommitish,assets)
[[ $(jq -r '.isDraft' <<<"$verified_json") == true ]] || {
  echo "release unexpectedly left Draft state." >&2
  exit 70
}
[[ $(jq -r '.isPrerelease' <<<"$verified_json") == false ]] || {
  echo "release unexpectedly became a prerelease." >&2
  exit 70
}
[[ $(jq -r '.targetCommitish' <<<"$verified_json") == "$target_sha" ]] || {
  echo "release target commit changed during upload." >&2
  exit 70
}

mapfile -t final_names < <(jq -r '.assets[].name' <<<"$verified_json" | sort)
mapfile -t sorted_expected < <(printf '%s\n' "${expected_names[@]}" | sort)
if [[ "${final_names[*]}" != "${sorted_expected[*]}" ]]; then
  echo "Draft Release does not contain the exact official asset set." >&2
  printf 'expected: %s\n' "${sorted_expected[*]}" >&2
  printf 'actual:   %s\n' "${final_names[*]}" >&2
  exit 70
fi

echo "Draft Release $tag contains the exact official assets and remains unpublished."
