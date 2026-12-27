"""Static flash-safety guard for dwm3001cdk-firmware.

Blocks forbidden full-chip erase flags and unapproved runtime NVMC/flash writes
in production firmware, scripts, and CI workflows. Preserves factory calibration
in nRF52833 Sectors 126-127 (0x0007E000-0x0007FFFF) and UICR.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

SCAN_EXTENSIONS = {".ps1", ".py", ".c", ".h", ".cmake", ".jlink", ".sh"}
SCAN_ROOTS = (
    "firmware/qorvo_qm33_motion_node",
    "firmware/nrf52840_dongle_motion_gateway",
    "tools",
    ".github/workflows",
)
SKIP_PARTS = ("tools/firmware_dumps", "__pycache__", ".pytest_cache")
SELF_REL = "tools/ci/check_flash_safety.py"
GUARD_FILE_REL = (
    "firmware/qorvo_qm33_motion_node/official_sdk_project/Common/src/comp971_qflash_ram_guard.c"
)

FORBIDDEN_ERASE_PATTERN = re.compile(r"(?:--chiperase|--eraseall|\beraseall\b)", re.IGNORECASE)
SAFE_WARNING_LINE_PATTERN = re.compile(
    r"^\s*(?:Write-Host|echo|print)\b.*\bNEVER\b.*(?:--chiperase|--eraseall|\beraseall\b)",
    re.IGNORECASE,
)
FORBIDDEN_FLASH_WRITE_PATTERN = re.compile(
    r"\b(?:nrfx_nvmc_page_erase|nrf_nvmc_page_erase|nrfx_nvmc_uicr_erase"
    r"|sd_flash_page_erase|sd_flash_write)\s*\("
)
C_BLOCK_COMMENT_PATTERN = re.compile(r"/\*.*?\*/", re.DOTALL)
C_LINE_COMMENT_PATTERN = re.compile(r"//[^\n]*")
HASH_COMMENT_PATTERN = re.compile(r"(?<!\S)#[^\n]*")


def _strip_comments(text: str, suffix: str) -> str:
    """Remove comments while keeping newlines so reported line numbers stay accurate."""

    def _blank(match: re.Match[str]) -> str:
        return re.sub(r"[^\n]", " ", match.group(0))

    cleaned = text
    if suffix in {".c", ".h"}:
        cleaned = C_BLOCK_COMMENT_PATTERN.sub(_blank, cleaned)
        cleaned = C_LINE_COMMENT_PATTERN.sub(_blank, cleaned)
    elif suffix in {".ps1", ".py", ".cmake", ".sh", ".yml", ".yaml"}:
        cleaned = HASH_COMMENT_PATTERN.sub(_blank, cleaned)
    elif suffix == ".jlink":
        cleaned = C_LINE_COMMENT_PATTERN.sub(_blank, cleaned)
    return cleaned


def scan_text(text: str, suffix: str, *, check_flash_writes: bool = False) -> list[str]:
    """Scan a single source text for forbidden erase flags and flash-write calls."""
    cleaned = _strip_comments(text, suffix)
    violations: list[str] = []

    for lineno, line in enumerate(cleaned.splitlines(), start=1):
        match = FORBIDDEN_ERASE_PATTERN.search(line)
        if match and not (
            SAFE_WARNING_LINE_PATTERN.search(line)
            and re.search(r"\b(?:nrfjprog|nrfutil)\b", line, re.IGNORECASE) is None
        ):
            violations.append(f"line {lineno}: forbidden erase flag/command '{match.group(0)}'")
        if check_flash_writes and suffix in {".c", ".h"}:
            fw_match = FORBIDDEN_FLASH_WRITE_PATTERN.search(line)
            if fw_match:
                violations.append(
                    f"line {lineno}: forbidden runtime flash call '{fw_match.group(0).rstrip('(')}'"
                )
    return violations


def _should_skip(rel_posix: str) -> bool:
    if rel_posix == SELF_REL:
        return True
    return any(part in rel_posix for part in SKIP_PARTS)


def _check_ram_guard(root: Path) -> list[str]:
    guard_path = root / GUARD_FILE_REL
    if not guard_path.is_file():
        return [f"{GUARD_FILE_REL}: missing mandatory RAM flash guard"]
    content = _strip_comments(guard_path.read_text(encoding="utf-8", errors="ignore"), ".c")
    if re.search(r"\bqflash_write\s*\(", content) is None:
        return [f"{GUARD_FILE_REL}: missing qflash_write() RAM-only stub definition"]
    return []


def scan_repo(root: Path) -> list[str]:
    """Scan repository roots for flash-safety violations."""
    violations = _check_ram_guard(root)

    for rel_root in SCAN_ROOTS:
        base = root / rel_root
        if not base.exists():
            continue
        for path in sorted(base.rglob("*")):
            if not path.is_file():
                continue
            suffix = path.suffix.lower()
            is_workflow = rel_root == ".github/workflows" and suffix in {".yml", ".yaml"}
            if suffix not in SCAN_EXTENSIONS and not is_workflow:
                continue
            rel_posix = path.relative_to(root).as_posix()
            if _should_skip(rel_posix):
                continue
            # Also skip test files that intentionally embed forbidden tokens as fixtures.
            if rel_posix.startswith("tests/"):
                continue
            check_writes = rel_posix.startswith("firmware/qorvo_qm33_motion_node/")
            text = path.read_text(encoding="utf-8", errors="ignore")
            for issue in scan_text(text, suffix, check_flash_writes=check_writes):
                violations.append(f"{rel_posix}: {issue}")
    return violations


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    violations = scan_repo(repo_root)
    if violations:
        print("FLASH SAFETY GUARD FAILED:", file=sys.stderr)
        for item in violations:
            print(f"  - {item}", file=sys.stderr)
        return 1
    print("Flash safety guard: OK (no forbidden erase/flash-write patterns found)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
