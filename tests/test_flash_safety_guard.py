"""Unit tests for the COMP971 static flash-safety guard."""

from __future__ import annotations

import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools.ci.check_flash_safety import scan_repo, scan_text  # noqa: E402


def test_live_repository_passes_flash_safety_guard() -> None:
    violations = scan_repo(REPO_ROOT)
    assert violations == [], f"Unexpected flash-safety violations: {violations}"


def test_rejects_chiperase_in_powershell() -> None:
    script = "nrfjprog --snr 760225805 --chiperase\n"
    violations = scan_text(script, ".ps1")
    assert len(violations) == 1
    assert "--chiperase" in violations[0]


def test_ignores_warning_comments() -> None:
    script = (
        "# NEVER run nrfjprog --chiperase on DWM3001CDK boards\n"
        "nrfjprog --snr 760225805 --program app.hex --sectorerase --verify --reset\n"
    )
    assert scan_text(script, ".ps1") == []

    c_source = "/* Do not call nrfx_nvmc_page_erase() or --chiperase */\nint ok = 1;\n"
    assert scan_text(c_source, ".c", check_flash_writes=True) == []

    banner = 'Write-Host "Safety Rule: --sectorerase ONLY (NEVER --chiperase)"\n'
    assert scan_text(banner, ".ps1") == []

    sneaky = 'Write-Host "NEVER --chiperase"; nrfjprog --chiperase\n'
    assert len(scan_text(sneaky, ".ps1")) == 1


def test_rejects_runtime_flash_erase_in_wearable_c() -> None:
    c_source = "void dangerous(void) {\n    nrfx_nvmc_page_erase(0x0007E000U);\n}\n"
    violations = scan_text(c_source, ".c", check_flash_writes=True)
    assert len(violations) == 1
    assert "nrfx_nvmc_page_erase" in violations[0]


def test_rejects_missing_ram_guard(tmp_path: Path) -> None:
    violations = scan_repo(tmp_path)
    assert len(violations) == 1
    assert "comp971_qflash_ram_guard.c" in violations[0]
