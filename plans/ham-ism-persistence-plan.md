# HAM/ISM Persistence Plan

## Goal

Persist the regulatory profile across reboots in [`RFM69HCW/RFM69HCW.ino`](RFM69HCW/RFM69HCW.ino):

- Once a ham license/callsign is declared with `/ham CALL`, the node boots into HAM mode on subsequent reboots.
- `/ism` clears the persisted mode and the saved ham license, returning the node to an unlicensed ISM-only state.
- ISM frequency is fixed at 434.500 MHz and cannot be changed by the operator or NVS.
- HAM frequency can be set freely within 430.000–440.000 MHz; the operator is responsible for legal frequency/band-plan use.
- The hard conducted-power ceiling of -2 dBm remains unchanged in every mode.

## Current state

- [`DEFAULT_FREQUENCY_HZ`](RFM69HCW/RFM69HCW.ino:146) is `434500000UL`.
- [`saveConfiguration()`](RFM69HCW/RFM69HCW.ino:772) stores `ism_frq` and `ham_frq`, but deliberately does not store `regulatoryMode` ([comment](RFM69HCW/RFM69HCW.ino:784)).
- [`loadConfiguration()`](RFM69HCW/RFM69HCW.ino:790) always ends with `activeFrequencyHz = ismFrequencyHz` ([line 838](RFM69HCW/RFM69HCW.ino:838)), so HAM mode is lost on reboot.
- [`activateRegulatoryProfile()`](RFM69HCW/RFM69HCW.ino:2910) updates the live mode and calls `reportSaveResult()` (which currently does not persist mode), and prints `reboot returns to ISM` ([line 2957](RFM69HCW/RFM69HCW.ino:2957)).
- [`frequencyAllowed()`](RFM69HCW/RFM69HCW.ino:845) accepts ISM frequencies anywhere in 434.040–434.790 MHz.
- `/freq` ([line 4056](RFM69HCW/RFM69HCW.ino:4056)) is domain-checked but allowed in both ISM and HAM; ISM edits persist to `ism_frq`.
- `/ism` ([line 4039](RFM69HCW/RFM69HCW.ino:4039)) switches the live profile to ISM but does not erase the saved license.
- `/factoryreset CONFIRM` ([line 4101](RFM69HCW/RFM69HCW.ino:4101)) already erases NVS and reboots into defaults.

## Decisions

### Boot and persistence semantics

- Persist an explicit NVS key, for example `reg_mode`:
  - `REG_MODE_ISM` (0) = unlicensed ISM-only state.
  - `REG_MODE_HAM` (1) = persistent licensed HAM profile.
- Persist the normalized callsign in `ham_call` and the operator-selected HAM frequency in `ham_frq`.
- On boot:
  - If `reg_mode == REG_MODE_HAM` and `ham_call` is a valid callsign, load HAM mode and restore `licensedCallsign`, `sourceCallsign = licensedCallsign`, and start the receiver on HAM.
  - If the saved `ham_frq` is missing or outside 430.000–440.000 MHz but the license is valid, stay in HAM mode with the valid callsign, force `activeFrequencyHz = 434.500 MHz`, report an NVS/frequency warning, and require `/freq` to select a legal HAM frequency.
  - If `reg_mode == REG_MODE_HAM` but `ham_call` is missing/invalid, fail safe to ISM and record a configuration fault rather than booting HAM without a license.
  - Otherwise boot in ISM with `activeFrequencyHz = DEFAULT_FREQUENCY_HZ`.
- `/ham CALL [COMPRESSION] [ENCRYPTION]` always stores `reg_mode = HAM`, `ham_call = CALL`, and the current `ham_frq` before `reportSaveResult()`.
- `/ism` must:
  - Clear the saved license (`ham_call` = empty).
  - Clear the persisted mode to `REG_MODE_ISM`.
  - Set `regulatoryMode = REG_MODE_ISM`.
  - Set `activeFrequencyHz = DEFAULT_FREQUENCY_HZ` (fixed ISM frequency).
  - Reset permissions to ISM defaults (`compressionAllowed = true`, `encryptionAllowed = true`).
  - Save NVS and restart the receiver.
- `/factoryreset CONFIRM` continues to clear NVS and reboot; it must therefore leave the node unlicensed and in ISM mode.

### ISM frequency lock

- ISM frequency is a compile-time constant: `ISM_FIXED_FREQUENCY_HZ = DEFAULT_FREQUENCY_HZ` (434.500 MHz).
- `loadConfiguration()` must ignore and preferably erase any legacy `ism_frq` value; ISM always uses `ISM_FIXED_FREQUENCY_HZ`.
- `saveConfiguration()` must stop writing or modifying `ism_frq`; legacy `ism_frq` should not affect boot behavior.
- A one-time migration or explicit cleanup may remove `ism_frq` from NVS so existing devices cannot retain a custom ISM frequency.
- `/freq` must be refused in ISM mode with a clear message: ISM frequency is fixed at 434.500 MHz and cannot be changed.
- `/freq` in HAM mode accepts only 430.000–440.000 MHz, updates `hamFrequencyHz` and `activeFrequencyHz`, persists `ham_frq`, and restarts the receiver.
- `regulatoryConfigurationValid()` must enforce:
  - ISM: `activeFrequencyHz == ISM_FIXED_FREQUENCY_HZ` (in addition to existing band/power checks).
  - HAM: `frequencyAllowed(REG_MODE_HAM, activeFrequencyHz)`.
- Frequency-specific power and occupied-bandwidth checks remain unchanged; ISM still requires `CONSERVATIVE_MODULATION_BW_HZ <= ISM_MAX_OCCUPIED_BW_HZ` and ERP accounting.

### HAM session permissions

- Callsign declaration is persisted. The HAM profile (mode, callsign, frequency) survives reboot.
- Compression/encryption permission is not a license declaration. Preserve the existing safe behavior: after any boot, HAM starts with both permissions OFF unless the operator explicitly enables them for the current session.
- `/ham CALL [COMPRESSION] [ENCRYPTION]` still controls the live HAM permissions for that boot session; these permissions are not persisted.
- ISM permissions remain both ON on boot.

### Source identity

- A booted HAM node must use the saved `licensedCallsign` as `sourceCallsign`, not the ISM node ID.
- A booted ISM node uses `ismNodeId`.
- Switching between modes must continue to call `copySourceIdentityForMode()` and enforce source identity in KISS as before.

## Implementation steps

1. **Update the header comment and constants**
   - Replace wording that says HAM is session-scoped, reboot always returns to ISM, and ISM frequencies are operator-selectable.
   - Add explicit constants for `ISM_FIXED_FREQUENCY_HZ` and persisted-mode values.
   - Document that `/ham` persists the license/profile and `/ism` clears both.

2. **Update NVS persistence in `resetConfigurationDefaults()`, `saveConfiguration()`, and `loadConfiguration()`**
   - Stop persisting `ism_frq`, or write only the fixed ISM constant and ignore legacy values on load.
   - Persist `reg_mode` and `ham_call`.
   - On load, apply the boot-state decision tree above and choose `activeFrequencyHz` accordingly.
   - If a valid persisted HAM license is present but `ham_frq` is missing or out of range, force `activeFrequencyHz = 434.500 MHz`, set `hamFrequencyHz = 434.500 MHz` (or keep the out-of-range value only as a non-active record), print a warning, and require `/freq` to set a legal HAM frequency.
   - Ensure `copySourceIdentityForMode()` is called after setting the restored mode.

3. **Update regulatory validation**
   - Add `ISM_FIXED_FREQUENCY_HZ` check for ISM in [`frequencyAllowed()`](RFM69HCW/RFM69HCW.ino:845) or [`regulatoryConfigurationValid()`](RFM69HCW/RFM69HCW.ino:870).
   - Keep HAM bounds 430.000–440.000 MHz.
   - Ensure any failed restore falls back to safe ISM plus error reporting; do not boot HAM without a valid callsign.

4. **Update profile transitions**
   - Make [`activateRegulatoryProfile()`](RFM69HCW/RFM69HCW.ino:2910) persist/clear the saved mode and license:
     - HAM: save the callsign, set HAM mode, persist `reg_mode`.
     - ISM: clear `ham_call`, clear `reg_mode`, restore fixed ISM frequency and ISM permissions.
   - Update its status messages and remove the statement that reboot returns to ISM.
   - Ensure `/ham` and HTTPS `/mode` both go through this same path.

5. **Update `/freq`**
   - Reject `/freq` in ISM with a fixed-frequency message.
   - In HAM, accept only 430.000–440.000 MHz, update and persist `ham_frq`, and restart the receiver.
   - Update help text from "set MHz ... domain-checked" to explain the ISM lock and HAM range.

6. **Update `/status`, `/help`, boot banner, HTTPS page, and JSON**
   - `/status`: report active mode, persisted mode, saved license, fixed ISM frequency, and HAM frequency.
   - Replace `Boot mode: ISM (ham mode is never restored from NVS)` with a statement describing the persisted mode.
   - Show which mode will be active after reboot.
   - Add fields to [`managementJson()`](RFM69HCW/RFM69HCW.ino:2999), for example `persisted_mode`, `ism_frequency_fixed`, and `ham_frequency_hz`.
   - Update HTTPS page text and forms: ISM mode is fixed at 434.500 MHz; HAM frequency editable only in HAM; `/ism` clears the saved license; add HAM frequency form if appropriate.
   - Update `/help` and boot banner to remove "session" wording.

7. **Update safety and telemetry**
   - Keep the -2 dBm bench lock and existing radio policy gate.
   - Ensure HAM boot restores the receiver and that a HAM boot with missing/invalid license is denied safely.
   - Add NVS load diagnostics for invalid saved mode/license/frequency.

8. **Update tests and bench procedure**
   - Test sequence:
     1. Factory reset -> boot ISM at 434.500 MHz.
     2. `/freq 434.500` or any ISM change -> refused.
     3. `/ham TESTCALL` -> active HAM; reboot -> still HAM, callsign TESTCALL, last HAM frequency restored.
     4. `/freq 431.000` -> accepted in HAM; reboot -> persists.
     5. `/ism` -> active ISM, saved license cleared, fixed 434.500 MHz; reboot -> ISM unlicensed.
     6. `HAM CALL` -> reboot -> HAM; `/factoryreset CONFIRM` -> reboot ISM unlicensed.
   - Update [`V6A2_Overnight_Link_Bench.py`](V6A2_Overnight_Link_Bench.py) status/verification checks for persisted mode, fixed ISM frequency, and HAM frequency persistence if the script exercises status/management.

## Risks and open checks

- NVS schema compatibility: adding `reg_mode` must not break existing V5/V6A saved identities or subnet settings.
- Callsign validity: a persisted license must pass `normalizeCallsign`; an invalid value must not enable HAM.
- Boot behavior when HAM frequency in NVS is outside 430–440 MHz: if the license is valid, stay HAM with `activeFrequencyHz` forced to 434.500 MHz, print a warning, and require `/freq` to select a legal HAM frequency; if the license is missing/invalid, fall back to unlicensed ISM. Never boot with an unvalidated active frequency.
- Existing devices may have an `ism_frq` value; migration must neutralize it so ISM is always 434.500 MHz.
- All paths that change mode (console `/ham`, `/ism`, HTTPS `/mode`) must share one persistence function to avoid divergence.
