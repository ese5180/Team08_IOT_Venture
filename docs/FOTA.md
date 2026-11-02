# FOTA over BLE (3.5.5) — nRF7002 DK

**What's set up**

| Requirement | How it's met |
|---|---|
| Bootloader | MCUboot, enabled in `app/sysbuild.conf` |
| Image stored in external flash | Secondary slot (`image-1`) on the DK's **mx25r64** 8 MB SPI flash — `app/boards/nrf7002dk_partitions.dtsi` |
| Signed with our own key | ECDSA-P256, `app/keys/calfwrap_signing_key.pem` (MCUboot rejects anything not signed with it) |
| Update over wireless | BLE, MCUmgr SMP service, via the **nRF Connect Device Manager** phone app |

The firmware version comes from `app/VERSION` and shows up in the BLE name (`CalfWrap-v1.0.0`), so you can see an update land.

---

## 1. Generate your signing key (once, one person)

In a normal Mac terminal:

```bash
cd ~/Downloads/baremetal-wireless-demo/app
mkdir -p keys
openssl ecparam -name prime256v1 -genkey -noout -out keys/calfwrap_signing_key.pem
```

- **Everyone on the team must build with this same file**, otherwise images built on one laptop are rejected by boards flashed from another. Share it privately (e.g. Penn Box/Drive), don't email it around.
- It's in `.gitignore` on purpose — a private key shouldn't live in the repo.

## 2. Build and flash v1 (by cable)

The flash layout changed (bootloader now lives at the start of flash), so:

1. Delete the old build folder: `rm -rf ~/Downloads/baremetal-wireless-demo/app/build`
2. VS Code → nRF Connect → **+ Add build configuration** → board `nrf7002dk/nrf5340/cpuapp` → **Generate and Build**.
   You should now see **three** images being built: `mcuboot`, `app`, `ipc_radio`.
3. **Erase and Flash to Board** (must erase this first time).
4. Serial log should show MCUboot starting, then:
   ```
   Calf Wrap firmware v1.0.0 starting
   Advertising as "CalfWrap-v1.0.0"
   ```

> If your iPhone was paired with the old firmware, pairing will fail now (the board's bonds were erased). iPhone **Settings → Bluetooth → CalfWrap → Forget This Device**, then reconnect.

## 3. Build v2 (don't flash it)

1. Edit `app/VERSION`: change `VERSION_MAJOR = 1` → `VERSION_MAJOR = 2`.
2. **Build** (normal build is fine). **Do not flash.**
3. The update file is `app/build/dfu_application.zip`
   (or `app/build/app/zephyr/zephyr.signed.bin` — either works in the app).
4. AirDrop it to your iPhone → save to **Files**.

## 4. Update over the air

1. Install **nRF Connect Device Manager** (Nordic, free) on your phone.
2. Open it → select **CalfWrap-v1.0.0** → accept pairing if asked.
3. **Image** tab → **Select File** → pick the zip/bin → **Start** → choose **Test and Confirm**.
4. Watch the upload progress → the board resets on its own.
5. ✅ Serial log: MCUboot copies the new image in, then
   ```
   Calf Wrap firmware v2.0.0 starting
   New image v2.0.0 confirmed
   Advertising as "CalfWrap-v2.0.0"
   ```
   and the phone now sees **CalfWrap-v2.0.0**.

### Bonus demo: wrong key gets rejected
Generate a second key (`openssl ... -out keys/wrong_key.pem`), temporarily point `SB_CONFIG_BOOT_SIGNATURE_KEY_FILE` at it, build v3, upload it. MCUboot refuses it and the board keeps running v2. Switch the key back afterwards.

---

## README answers (3.5.1) — fill in the sizes from your build log

- **How large is your bootloader?** MCUboot uses ___ KB of its 64 KB partition (`mcuboot` "FLASH: Used Size" line in the build output).
- **How large is your application?** ___ KB (`app` "FLASH: Used Size"; ~150 KB before FOTA was added) in a 928 KB slot.
- **Bootloader or application handles the download?** The **application**. Its MCUmgr SMP service receives the image over BLE and writes it to the secondary slot. MCUboot only verifies and installs it on the next boot.
- **Wireless used?** Bluetooth Low Energy.
- **Why this one?** It's the product's only radio link; the phone is already the user's gateway, so updates go through the same path. (The DK's Wi-Fi isn't part of the product design.)
- **Where are images stored?** Secondary slot on the DK's external 8 MB **mx25r64** SPI NOR flash; the running image is in internal flash.
- **Failure handling:**
  - *Invalid signature* → MCUboot verifies the ECDSA-P256 signature against our public key (built into MCUboot) and won't install the image.
  - *Corrupted download* → image hash check fails, so it's rejected the same way.
  - *Faulty code with a valid signature* → swap-using-move with test/confirm: the new image boots in "test" mode and only confirms itself after Bluetooth comes up. If it crashes first, the next reset swaps the old image back.
  - *Unauthorised upload* → the update service requires an encrypted, paired link (SERS-02).
