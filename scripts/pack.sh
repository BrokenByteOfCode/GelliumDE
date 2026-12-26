#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${PROJECT_DIR}/build"
OUTPUT_ZIP="${1:-${BUILD_DIR}/gellium-de.zip}"

if [[ ! -d "${BUILD_DIR}" ]]; then
	cmake -S "${PROJECT_DIR}" -B "${BUILD_DIR}"
fi

cmake --build "${BUILD_DIR}"

STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGE_DIR}"' EXIT

PKG_ROOT="${STAGE_DIR}/gellium-de"
mkdir -p "${PKG_ROOT}/bin" "${PKG_ROOT}/lib/pkgconfig" "${PKG_ROOT}/include/corban" "${PKG_ROOT}/share/gellium"

cmake --install "${BUILD_DIR}" --prefix "${PKG_ROOT}" >/dev/null

cp "${BUILD_DIR}/gellium-wm" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-shell" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-settings" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-canopener" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-file-manager" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-locator" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-sudoficy" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-ctl" "${PKG_ROOT}/bin/"
cp "${BUILD_DIR}/gellium-portal" "${PKG_ROOT}/bin/"
cp "${PROJECT_DIR}/scripts/start-gellium.sh" "${PKG_ROOT}/bin/"
chmod 0755 "${PKG_ROOT}/bin/"*

cp -R "${PROJECT_DIR}/data/"* "${PKG_ROOT}/share/gellium/"
cp -R "${PROJECT_DIR}/LICENSES" "${PKG_ROOT}/"
cp "${PROJECT_DIR}/LICENSE" "${PROJECT_DIR}/README.md" "${PKG_ROOT}/"

OUT_ABS="$(mkdir -p "$(dirname "${OUTPUT_ZIP}")" && cd "$(dirname "${OUTPUT_ZIP}")" && pwd)/$(basename "${OUTPUT_ZIP}")"
rm -f "${OUT_ABS}"

(cd "${STAGE_DIR}" && zip -r -y -q "${OUT_ABS}" "gellium-de")
printf 'Packed: %s\n' "${OUT_ABS}"
