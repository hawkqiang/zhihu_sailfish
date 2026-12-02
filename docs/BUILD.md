# Building zhihu_sailfish

## Environment used (verified on this machine)

| Item | Value |
|---|---|
| Sailfish SDK | 3.13.5 (Stable), installed at `C:\SailfishOS` |
| Build engine VM | `Sailfish SDK Build Engine`, VirtualBox 7.2.22, started via `sfdk engine start` |
| Engine login | `ssh -i <key> -p 2222 mersdk@127.0.0.1` |
| Targets | `SailfishOS-5.1.0.11-aarch64`, `-armv7hl`, `-i486` |
| Qt in sysroot | 5.6.3, Sailfish.Silica present, **no QtWebView / QtWebKit** |
| Cross toolchain | `/srv/mer/toolings/SailfishOS-5.1.0.11/opt/cross/bin/*-gcc` |

## 1. Start the build engine

```powershell
$env:MSYSTEM = 'MINGW64'
C:\SailfishOS\bin\sfdk.exe engine start
```

Verify it is up:

```powershell
& "C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" list runningvms
Test-NetConnection 127.0.0.1 -Port 2222
```

The engine forwards SSH to `127.0.0.1:2222`.

### SSH key permissions on Windows

Windows OpenSSH refuses the SDK key because it is world-readable:

```
Permissions for '...\sdk' are too open.
```

Copy the key somewhere private and tighten the ACL:

```powershell
Copy-Item C:\SailfishOS\vmshare\ssh\private_keys\sdk _work\vmsdk.key
icacls _work\vmsdk.key /inheritance:r /grant:r "$($env:USERNAME):(R)"
```

Then:

```powershell
ssh -i _work\vmsdk.key -p 2222 -o StrictHostKeyChecking=no -o UserKnownHostsFile=NUL mersdk@127.0.0.1
```

The Windows `C:\Users\<you>` tree is mounted in the engine as
`/c/Users/<you>.raw`, so the project is reachable without copying.

## 2. Build

From the engine:

```bash
cd /c/Users/<you>.raw/project/project2/zhihu_sailfish
mb2 -t SailfishOS-5.1.0.11-aarch64 build
```

or with the helper (also copies artifacts to `dist/` and checks the real
ELF architecture of the packaged binary):

```bash
bash tools/build.sh
```

## 3. Two packaging pitfalls that cost time — both fixed here

### a) The spec file must end with a newline

Without a trailing `\n`, RPM silently drops the final section and reports:

```
error: no description in %changelog
```

which then also causes `rpmlint` to raise
`E: no-changelogname-tag`. The fix is one byte: ensure the file ends with `\n`.

### b) Cross-target contamination

Running `mb2 -t <target>` for a second architecture while `Makefile` and `*.o`
from the first target are still present reuses them, producing an RPM whose
**binary is the wrong architecture**. The symptom was an armv7hl package that
`rpmlint` could not disassemble:

```
E: objdump-failed ... file format not recognized
```

Always remove build state between targets. `tools/build.sh` does this, and it
verifies the ELF class of the packaged binary after each build.

## 4. Verifying an artifact

```bash
# what's inside
rpm -qlp dist/zhihu_sailfish-0.1.0-1.aarch64.rpm

# is the binary really ARM64?
mkdir /tmp/x && cd /tmp/x
rpm2cpio <path>.rpm | cpio -id ./usr/bin/zhihu_sailfish
file usr/bin/zhihu_sailfish
# -> ELF 64-bit LSB pie executable, ARM aarch64
```

Verified results:

| Package | Size | Binary |
|---|---|---|
| `zhihu_sailfish-0.1.0-1.aarch64.rpm` | 80.8 KB | ELF 64-bit ARM aarch64 |
| `zhihu_sailfish-0.1.0-1.armv7hl.rpm` | 77.4 KB | ELF 32-bit ARM |

## 5. Remaining `rpmlint` warnings

Both packages still report:

```
W: unstripped-binary-or-object /usr/bin/zhihu_sailfish
W: invalid-license GPL-3.0-or-later
```

These are **warnings, not errors**; the packages install and are structurally
valid. The first appears because no `-debuginfo` subpackage is produced (the
`%files` list intentionally ships the single binary); the second is the SFOS
`rpmlint` 2.0 licence allow-list not recognising the SPDX string, while
`GPL-3.0` also warns. Both are cosmetic and can be silenced with an
`rpmlintrc` if a cleaner lint is required.

## 6. Not yet verified

- Running the app on a real Sailfish device or in the emulator.
- The authenticated endpoints (`following`, comment posting, answer
  publishing) against a real logged-in session.
- Whether Zhihu currently serves the app endpoints used for the guest
  recommendation feed without device credentials.

Those need a device or emulator session and were outside what this
environment could confirm.