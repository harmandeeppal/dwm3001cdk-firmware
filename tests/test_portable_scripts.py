"""Regression tests ensuring operational scripts stay portable and repo hygiene holds."""

from __future__ import annotations

from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]

PORTABLE_FILES = (
    "tools/build_unified_motion_node.ps1",
    "tools/build_motion_node.ps1",
    "tools/flash_motion_node.ps1",
    "tools/live_six_node_viewer.ps1",
    "tools/prepare_step28b_dataset.py",
    "tools/check_environment.ps1",
    "tools/README.md",
)

FORBIDDEN_SUBSTRINGS = (
    r"C:\Users\harma",
    r"\hardware\\",
    r".\hardware",
    "hardware/outputs",
    "hardware/tools",
)


def test_operational_scripts_have_no_hardcoded_user_or_legacy_hardware_paths() -> None:
    violations: list[str] = []
    for rel_path in PORTABLE_FILES:
        text = (REPO_ROOT / rel_path).read_text(encoding="utf-8")
        for token in FORBIDDEN_SUBSTRINGS:
            if token in text:
                violations.append(f"{rel_path} contains forbidden hardcoded path token {token!r}")
    assert violations == [], "\n".join(violations)


def test_build_scripts_use_env_var_and_dynamic_tool_lookup() -> None:
    for rel_path in ("tools/build_unified_motion_node.ps1", "tools/build_motion_node.ps1"):
        text = (REPO_ROOT / rel_path).read_text(encoding="utf-8")
        assert "COMP971_QORVO_SDK_DIR" in text
        assert "Get-Command" in text
        assert "$PSScriptRoot" in text


def test_environment_preflight_script_exists_and_checks_safety() -> None:
    preflight = REPO_ROOT / "tools/check_environment.ps1"
    assert preflight.is_file()
    text = preflight.read_text(encoding="utf-8")
    assert "COMP971_QORVO_SDK_DIR" in text
    assert "check_flash_safety.py" in text
    assert "validate_config.py" in text


def test_gitignore_blocks_build_dirs_objects_and_firmware_dumps() -> None:
    gitignore = (REPO_ROOT / ".gitignore").read_text(encoding="utf-8")
    for pattern in ("_build*/", "tools/firmware_dumps/", "*.obj"):
        assert pattern in gitignore, f"Missing {pattern!r} in .gitignore"
