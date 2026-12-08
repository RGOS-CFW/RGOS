#!/usr/bin/env python3
"""Cores come from the buildbot at build time and are preinstalled on first launch; the launcher has no core installer."""
import pathlib, re, subprocess, sys, tempfile
ROOT = pathlib.Path(__file__).resolve().parents[3]
bad = 0
def check(ok, what):
    global bad
    print(("ok  : " if ok else "FAIL: ") + what)
    bad += not ok
check(not (ROOT / "packages/emulators").exists(), "no emulator packages")
for f in ["config/buildroot/rgos_defconfig", "config/buildroot/rgos_tsps_defconfig"]:
    t = (ROOT / f).read_text()
    check(not re.search(r"RGOS_(?!INIT|LAUNCHER|RETROARCH)\w+=y", t), f + " builds no cores from source")
build = (ROOT / "scripts/build.sh").read_text()
check("emulators" not in build and "libretro.git" not in build, "build.sh builds no cores from source")
check("stage_cores" in build and "buildbot.libretro.com" in build and "cores-pre" in build, "build.sh downloads the buildbot cores into the payload")
launcher0 = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
check("cores_preinstall" in launcher0 and "/cores-pre/" in launcher0 and ".preinstalled" in launcher0, "launcher preinstalls the payload's cores once")
launcher = (ROOT / "distributions/RGOS/src/launcher/launcher.c").read_text()
check('"/lib/' not in launcher, "launcher does not look for cores in /lib")
for f in ["config/buildroot/rgos_defconfig", "config/buildroot/rgos_tsps_defconfig"]:
    t = (ROOT / f).read_text()
    check(all(k in t for k in ["WPA_SUPPLICANT=y", "DHCPCD=y", "LIBCURL_CURL=y", "CA_CERTIFICATES=y", "UNZIP=y"]), f + " has the Wi-Fi tools")
check("Connectivity" in launcher and "SC_CONN" in launcher, "Settings has a Connectivity group")
check("HB_CORES" not in launcher and "SC_CORES" not in launcher and "core_download" not in launcher, "no Core Installer screen")
with tempfile.TemporaryDirectory() as t:
    exe = t + "/self"
    subprocess.run(["gcc", "-w", "-DRGOS_SELFTEST", "-I" + str(ROOT / "distributions/RGOS/src/common"), "-o", exe,
                    str(ROOT / "distributions/RGOS/src/launcher/launcher.c"), "-lm"], check=True)
    r = subprocess.run([exe, "cores", t + "/share"], capture_output=True, text=True)
    check(r.returncode == 0 and "FAIL" not in r.stdout, "core table self-test")
    r = subprocess.run([exe, "wifi", t + "/wifi"], capture_output=True, text=True)
    check(r.returncode == 0 and "FAIL" not in r.stdout, "Wi-Fi self-test")
sys.exit(1 if bad else 0)
