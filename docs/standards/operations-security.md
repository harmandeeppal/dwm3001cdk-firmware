# Operations, Hardware Safety & Security Standards

Security and safety rules for `dwm3001cdk-firmware`. Because this project operates physical radio hardware with irrecoverable factory calibration, **hardware safety is treated with the same severity as secret protection**.

## 1. Flash, OTP & Factory Calibration Protection

- **Protected regions:** nRF52833 Flash Sectors 126 and 127 (`0x0007E000`–`0x0007FFFF`) and UICR contain factory crystal trim and DW3110 antenna delay calibration constants.
- **Forbidden command:** `nrfjprog --chiperase` is strictly prohibited in all workflows, scripts, docs, and agent actions.
- **Required command:** Always flash with `--sectorerase --verify --reset` via [tools/flash_motion_node.ps1](../../tools/flash_motion_node.ps1), which performs pre-flash and post-flash Sector 126 and UICR verification checks.
- **Runtime protection:** `comp971_qflash_ram_guard.c` intercepts `qflash_write()` in RAM so the Qorvo stack never writes to flash during runtime. Removing it requires an approved ADR and human sign-off.
- **Golden backups:** Keep `backups/` read-only. Never write build output, logs, or temporary files inside `backups/`.
- **Electrical safety:** Power external ICM-20948 modules strictly from 3.3 V (never connect raw 5 V to the 3.3 V I2C rail without regulation). Connect only the target board when flashing by serial number.

## 2. Untrusted External Inputs

Treat BLE notifications, USB serial byte streams, JSON configuration files, capture archives, and CLI arguments as untrusted input:

- **BLE & USB framing:** Verify sync bytes (`0xC9 0x71`), protocol version, message type, exact payload length, and negotiated ATT MTU before copying or parsing payloads. Discard malformed frames and increment explicit error counters (`bad_packets`, `malformed_frames`).
- **Bounds checking:** Clamp or reject out-of-range node indices, sample counts (`1..9`), and pair indices (`0..4`) before indexing any array.
- **CRC verification:** Validate CRC32 checksums on retained/frozen stall snapshots before trusting or forwarding post-reset records.
- **File paths:** Validate user-supplied paths and avoid executing shell command strings built from untrusted filenames or branch names.

## 3. Secrets, Dependencies & Supply Chain (DevSecOps)

- **Zero hardcoded secrets:** Never commit API keys, GitHub tokens, SSH keys, passwords, or `.env` files. Read secrets strictly from environment variables or OS keyrings.
- **Rotate immediately** if any credential is accidentally exposed — deleting a commit is insufficient.
- **Secret scanning:** Automated TruffleHog scanning runs on PRs and weekly history audits once CI workflows are enabled.
- **Dependency hygiene:** Audit Python dependencies with `pip-audit` and GitHub Dependency Review; export SBOM periodically.
- **Licensing & IP:** Do **not** commit proprietary vendor SDK trees (`DW3_QM33_SDK`) or proprietary PDFs (`official_docs/`). Reference official vendor download links in `README.md`.

## 4. Repository & Binary Artifact Hygiene

- **Large-file guardrail:** Do not commit files larger than **5 MB** without explicit justification and approval (GitHub hard-blocks files over 100 MB). Raw multi-hundred-MB RAM dumps, decoded JSONL dumps, and scratch binaries (e.g., `tools/firmware_dumps/`, `_build_*`) stay untracked/ignored.
- **Compact fixtures only:** Commit trimmed `< 500 KB` binary replay fixtures for CI tests instead of full soak dumps.
- **Privacy by design:** If future on-body trials include human-participant metadata, anonymize participant IDs and never commit personally identifiable information (PII).

## 5. Observability & Honest Telemetry

- Count every loss event explicitly: IMU queue drops, BLE notification failures, UWB timeouts (`33`), late TX (`32` / `HPDWARN`), PHY decode errors (`34`), USB queue drops, and sequence gaps.
- Never replace invalid UWB ranges with smoothed or stale values during raw acquisition; carry explicit validity and age metadata instead.
- A metric that nothing updates or verifies is misleading — remove it or wire it properly.

## 6. Human Approval Gates

Explicit human approval is required before:

- Flashing physical DWM3001CDK boards or the nRF52840 gateway dongle
- Changing UICR, calibration constants, or flash protection guards
- Merging `dev` into `main` (production release)
- Deleting files, force-pushing (never allowed on `plan`/`dev`/`main`), or changing GitHub branch rulesets
- Publishing external releases or adding paid/external services
