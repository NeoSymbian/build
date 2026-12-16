"""components -- the registry build_mmp.py builds from: Symbian's minigui configuration.

Key = the LIBRARY stem clients name in their .mmp (`LIBRARY estor.lib` -> "estor").
Fields:
    mmp     path of the REAL 2010 .mmp, relative to src/
    rom     file name in the ROM / import-block name (default: <key>.dll|.exe by type)
    def     override .def path (relative to src/) when the abld rule can't find it
    defs    extra -D macros          flags   extra g++ flags
    nosrc   True: ignore the mmp SOURCE list (component is extra-only, e.g. a null provider)
    extra   extra source files (repo-relative) -- our own null providers
    rtti    True: compile with -frtti
    heap_max    EXE heap max override (bytes) when the mmp's EPOCHEAPSIZE is too small
    foff_dynamic  True: _FOFF with a run-time index (estor) -- keep the classic _FOFF from the prefix header
    allow_wsd   True to accept writable static data in a DLL
    rsc_only    True: build the mmp's resources only (no image)
    rom_data    data files the component needs in the ROM: ["Z path=repo-relative file", ...] (kernel/rom_args.py)
    export_archives  True: .def names the archives (libgcc, libsupc++ with rtti) define are exported too
    unwinder    True: links libgcc's real EHABI personality routines (drtaeabi), not toolchain/dll_rt/unwind_markers.cpp
    c_sources   True: the mmp's .c files compile as C (gnu89), as abld built them (estlib, Open C), not as C++
    cxx_runtime True: C++ exceptions with the runtime imported from DRTAEABI.DLL (__cxa_*, the EHABI personality
                routines), not a private libsupc++ copy
    stub    UID3: a generated DLL <key>.dll with that UID and every export unimplemented (a library the release has no
            source for, which old binaries load -- emitter/build_mmp.py stub_project)
    no_gcchelp  True: without the kernel's gcchelp.cpp (its per-image operator new/delete): scppnwdl, which is them

BUILTIN: providers built by their own scripts (euser/efsrv/hal/efile).
"""
import os

import devlink


G = "oss.FCL.sf.os.graphics"
OSSRV = "oss.FCL.sf.os.ossrv"
PDATA = "oss.FCL.sf.os.persistentdata"
TXT = "oss.FCL.sf.os.textandloc"
CUI = "oss.FCL.sf.mw.classicui"
SWI = "oss.FCL.sf.mw.appinstall/installationservices/swi"
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# <usif/usifcommon.h>, which SWI's headers include under SYMBIAN_UNIVERSAL_INSTALL_FRAMEWORK and the release lacks
USIF = ["-idirafter", os.path.join(REPO, "toolchain", "shims", "usif")]

BUILTIN = {
    "euser": ("euser.dll", __import__("build_euser_dll").DEF_PATH),
    "efsrv": ("efsrv.dll", devlink.EFSRV_DEF),
    "hal": ("hal.dll", devlink.HAL_DEF),
    "efile": ("efile.exe", devlink.EFILE_DEF),
}

COMPONENTS = {
    # --- tier 1: euser-only leaves ---
    "palette": dict(mmp=f"{G}/graphicsdeviceinterface/colourpalette/group/palette.mmp"),
    "lookuptable": dict(mmp=f"{G}/graphicsdeviceinterface/gdi/group/lookuptable.mmp"),
    "linebreak": dict(mmp=f"{TXT}/fontservices/textbase/group/LineBreak.mmp"),
    # --- tier 2 ---
    "estor": dict(mmp=f"{PDATA}/persistentstorage/store/BMAKE/ESTOR.MMP", foff_dynamic=True),
    "bsul": dict(mmp=f"{OSSRV}/lowlevellibsandfws/apputils/bsul/group/bsul.mmp"),
    "centralrepository": dict(mmp=f"{PDATA}/persistentstorage/centralrepository/group/cenrepcli.mmp"),
    "centralrepositorysrv": dict(mmp=f"{PDATA}/persistentstorage/centralrepository/group/cenrepsrv.mmp"),
    "abclient": dict(mmp=f"{OSSRV}/genericservices/activebackupclient/group/abclient.mmp"),
    "bsulinifile": dict(mmp=f"{OSSRV}/lowlevellibsandfws/apputils/bsul/group/bsulinifile.mmp"),
    "charconv": dict(mmp=f"{TXT}/charconvfw/charconv_fw/group/charconv.mmp"),
    "sysutil": dict(mmp="oss.FCL.sf.os.devicesrv/commonservices/sysutil/group/sysutil.mmp"),
    # the System Agent server defines the platform's P&S keys (e.g. the software-install key apparc's installation monitor needs)
    "sysagt2svr": dict(mmp=f"{OSSRV}/genericservices/systemagent/group/SysAgt2Svr.mmp"),
    "sysagt2cli": dict(mmp=f"{OSSRV}/genericservices/systemagent/group/SysAgt2Cli.mmp"),
    # the Content Access Framework (the skin server asks it whether a skin file is DRM-protected) + its plain-file agent
    "cafutils": dict(mmp="oss.FCL.sf.os.security/contentmgmt/contentaccessfwfordrm/group/CafUtils.mmp"),
    "caf": dict(mmp="oss.FCL.sf.os.security/contentmgmt/contentaccessfwfordrm/group/caf.mmp"),
    "f32agentui": dict(mmp="oss.FCL.sf.os.security/contentmgmt/contentaccessfwfordrm/group/f32agentui.mmp"),
    "f32agent": dict(mmp="oss.FCL.sf.os.security/contentmgmt/contentaccessfwfordrm/group/f32agent.mmp"),
    # the backup server (CBaBackupSessionWrapper: the apparc server registers with it at start-up)
    "baksrv": dict(mmp=f"{OSSRV}/lowlevellibsandfws/apputils/group/Baksrv.mmp"),
    "baksrvs": dict(mmp=f"{OSSRV}/lowlevellibsandfws/apputils/group/Baksrvs.mmp"),
    # ...which, with a window server running, loads Uikon's full backup server
    "eikbackupsrv": dict(mmp=f"{CUI}/commonuisupport/uikon/group/EIKBACKUPSRV.MMP"),
    # --- tier 3 ---
    "bafl": dict(mmp=f"{OSSRV}/lowlevellibsandfws/apputils/group/BAFL.MMP"),
    "ecompatchdata": dict(mmp=f"{OSSRV}/lowlevellibsandfws/pluginfw/Framework/MMPFiles/EComPatchData.mmp"),
    "ecom": dict(mmp=f"{OSSRV}/lowlevellibsandfws/pluginfw/Framework/MMPFiles/ECom.mmp"),
    "ecomserver": dict(mmp=f"{OSSRV}/lowlevellibsandfws/pluginfw/Framework/MMPFiles/EComServer.mmp"),
    # --- graphics ---
    "gdi": dict(mmp=f"{G}/graphicsdeviceinterface/gdi/group/GDI.MMP"),
    "fntstr": dict(mmp=f"{TXT}/fontservices/fontstore/group/FNTSTORE.MMP"),
    "fbscli": dict(mmp=f"{G}/fbs/fontandbitmapserver/group/FBSCLI.MMP", rtti=True),
    "fbserv": dict(mmp=f"{G}/fbs/fontandbitmapserver/group/FBSERV.MMP"),
    "scdv": dict(mmp=f"{G}/graphicsdeviceinterface/screendriver/group/generic.mmp", rom="scdv.dll"),
    "bitgdi": dict(mmp=f"{G}/graphicsdeviceinterface/bitgdi/group/BITGDI.MMP", rom="bitgdi.dll"),
    # no GPU resource provider and no compositor on this board: null providers with the REAL .def ordinal tables
    "sgresource": dict(mmp=f"{G}/graphicsresourceservices/graphicsresourceimplementation/group/sgresource_sw.mmp",
                       rom="sgresource.dll", nosrc=True, extra=["toolchain/shims/sgresource_null.cpp"],
                       **{"def": f"{G}/graphicsresourceservices/graphicsresourceinterface/eabi/sgresourceu.def"}),
    "surfaceupdateclient": dict(mmp=f"{G}/graphicscomposition/surfaceupdate/group/surfaceupdateclient.mmp",
                                nosrc=True, extra=["toolchain/shims/surfaceupdateclient_null.cpp"],
                                **{"def": f"{G}/graphicscomposition/surfaceupdate/eabi/surfaceupdateclientU.def"}),
    # the bitmap font rasterizer plug-in: FBS's own stub (no vector stack in this configuration)
    "fbsrasterizer": dict(mmp=f"{G}/fbs/fontandbitmapserver/group/stubrasterizer.mmp", rom="fbsrasterizer.dll",
                          **{"def": f"{G}/fbs/fontandbitmapserver/eabi/fbsrasterizeru.def"}),
    # --- window server (non-NGA) ---
    "ektran": dict(mmp="oss.FCL.sf.os.kernelhwsrv/kernel/eka/ewsrv/ektran.mmp"),
    "ws32": dict(mmp=f"{G}/windowing/windowserver/group/w32_nonnga.mmp", rom="ws32.dll", rtti=True),
    "wsgraphicdrawer": dict(mmp=f"{G}/windowing/windowserver/group/wsgraphicdrawer_nonnga.mmp",
                            rom="wsgraphicdrawer.dll"),
    "wserv": dict(mmp=f"{G}/windowing/windowserver/group/openwfc/wserv_nonnga.mmp", rom="wserv.exe",
                  heap_max=16777216),
    "wsstdplugin": dict(mmp=f"{G}/windowing/windowserver/group/stdplugin_nonnga.mmp", rom="2001b70b.dll"),
    # the window server's remote GC (draw commands recorded for replay): Avkon's transitions record controls with it
    "remotegc": dict(mmp=f"{G}/windowing/windowserver/group/remotegc_nonnga.mmp", rom="remotegc.dll"),
    "domaincli": dict(mmp="oss.FCL.sf.os.kernelhwsrv/userlibandfileserver/domainmgr/group/domaincli.mmp"),
    "domainsrv": dict(mmp="oss.FCL.sf.os.kernelhwsrv/userlibandfileserver/domainmgr/group/domainsrv.mmp"),
    "econswserv": dict(mmp=f"{G}/windowing/windowserver/minigui/group/econswserv.mmp"),
    # NeoSymbian: the stock text console (a client of !E32WindowServer), ECONS.DLL in the UI ROM (kernel/rom_args.py)
    # where the Rust UI replaces the window server and its Terminal app serves !E32WindowServer
    "econs": dict(mmp="oss.FCL.sf.os.kernelhwsrv/kernel/eka/ewsrv/econs.mmp", rom="econs_twin.dll"),
    # ours: NeoNet's C++ client (apps/neonet/neonet.h) for 2010-style programs and ESOCK, and its phone test
    "neonet": dict(mmp="../apps/neonet/neonet.mmp"),
    "neonett": dict(mmp="../apps/neonet/neonett.mmp"),
    # NeoSymbian: the debug serial port test (NeoSymbian/kernel T5; tools/test-serial-qemu.py runs it)
    "neocom": dict(mmp="oss.FCL.sf.os.kernelhwsrv/kerneltest/e32test/arm64/t_a64_serial.mmp"),
    "perfmon": dict(mmp="oss.FCL.sf.app.rndtools/perfmon/group/perfmon.mmp"),
    # --- the SIS registry (docs apps/store.md ST9): the 2010 client from its own sources, which starts SISREG.EXE
    # (NeoSymbian/store, rust/exes.txt; appinstall's sisregistryclientserver.h names it) and SISREG answers from
    # NEOINST's records. What needs SWI's controller and certificate stack (not built) falls to the loud
    # unimplemented-export stub. SWI's SID checker (ECOM) is what AppArc asks before it lists an app on E: ---
    "sisregistryclient": dict(mmp=f"{SWI}/group/sisregistryclient.mmp", flags=USIF,
                              **{"def": f"{SWI}/eabi/sisregistryclient_v2U.def"}),
    "swisidchecker": dict(mmp=f"{SWI}/group/swisidchecker.mmp", flags=USIF),
    # --- the 3-DLL locale (SYMBIAN_DISTINCT_LOCALE_MODEL): from uiresources master (BRANCH_RCL_3 has no loce32) ---
    "elocl_language_en_gb": dict(
        mmp="oss.FCL.sf.mw.uiresources@master/locales/loce32/language/group/elocl_language_en_gb.mmp", rom="elocl_lan.001"),
    "elocl_region_gb": dict(
        mmp="oss.FCL.sf.mw.uiresources@master/locales/loce32/region/group/elocl_region_gb.mmp", rom="elocl_reg.826",
        flags=["-finput-charset=ISO-8859-1"]),
    "elocl_collation_en": dict(
        mmp="oss.FCL.sf.mw.uiresources@master/locales/loce32/collation/group/elocl_collation_en.mmp", rom="elocl_col.001"),
}

# fshell, the debug-access text shell (NeoSymbian/fshell; emitter/fshell_components.py)
from fshell_components import COMPONENTS as FSHELL_COMPONENTS  # noqa: E402

COMPONENTS.update(FSHELL_COMPONENTS)
# swi: SWI's launcher headers name USIF types and Symbian's TOCSPOutcome, both missing from the release (store ST9)
COMPONENTS["fshswi"]["flags"] = USIF + ["-include", os.path.join(REPO, "toolchain", "shims", "usif", "swi_ocsp.h")]

# ESOCK over NeoNet (docs hardware/wifi.md W5a/W7; emitter/comms_components.py)
from comms_components import COMPONENTS as COMMS_COMPONENTS  # noqa: E402

COMPONENTS.update(COMMS_COMPONENTS)

# the legacy environment (NeoSymbian/legacy, pinned in sources.lock as src/legacy): the application framework, Uikon,
# Avkon and LEGACY.EXE, which old S60 apps run on inside neoui
LEGACY = os.path.join(REPO, "src", "legacy", "components.py")
if os.path.isfile(LEGACY):
    import importlib.util  # noqa: E402

    _spec = importlib.util.spec_from_file_location("legacy_components", LEGACY)
    _legacy = importlib.util.module_from_spec(_spec)
    _spec.loader.exec_module(_legacy)
    COMPONENTS.update(_legacy.COMPONENTS)


def rom_name(key: str, targettype: str = "dll") -> str:
    c = COMPONENTS[key]
    if "rom" in c:
        return c["rom"]
    return key + (".exe" if targettype in ("exe", "exexp", "stdexe") else ".dll")
