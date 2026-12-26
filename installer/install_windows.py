"""The Windows installer: builds Alter Echo from the player's own disc image.

"Install Alter Echo.bat" runs it with the Python in the same .zip. It asks
where to install and for the disc image, copies the files next to this script
there, and runs bootstrap.py, which downloads the build tools and builds the
game. Then it adds a Start Menu shortcut.

    /dir <folder> /iso <disc image>   no dialogs (for testing)
    /noshortcut                       leaves the Start Menu alone
    /jobs N                           compile N files at a time (default: the
                                      PC's threads, as many as memory holds)
    /unpackonly                       only copy the files, no build (for testing)

It is a script run by Python's own signed program, not an .exe of ours:
virus scanners took the unsigned .exe it used to be for malware (fix 82 in
DEVLOG.md).
"""
import ctypes
import filecmp
import os
import shutil
import subprocess
import sys
import uuid
from ctypes import wintypes

TITLE = "Alter Echo installer"
HERE = os.path.dirname(os.path.abspath(__file__))
PARTS = ("python", "alter-echo-recomp", "xboxrecomp", "bootstrap.py")

user32, shell32, ole32 = ctypes.windll.user32, ctypes.windll.shell32, ctypes.windll.ole32
comdlg32 = ctypes.windll.comdlg32

# ---- the dialogs -------------------------------------------------------------

MB_OKCANCEL, MB_YESNO, MB_ICONERROR, MB_ICONINFORMATION, MB_SETFOREGROUND = 1, 4, 0x10, 0x40, 0x10000
IDOK, IDYES = 1, 6


def message(text, flags):
    return user32.MessageBoxW(None, text, TITLE, flags | MB_SETFOREGROUND)


class BROWSEINFOW(ctypes.Structure):
    _fields_ = [("hwndOwner", wintypes.HWND), ("pidlRoot", ctypes.c_void_p),
                ("pszDisplayName", ctypes.c_void_p), ("lpszTitle", wintypes.LPCWSTR),
                ("ulFlags", wintypes.UINT), ("lpfn", ctypes.c_void_p),
                ("lParam", wintypes.LPARAM), ("iImage", ctypes.c_int)]


def ask_folder():
    name, path = ctypes.create_unicode_buffer(260), ctypes.create_unicode_buffer(260)
    bi = BROWSEINFOW(pszDisplayName=ctypes.addressof(name),
                     lpszTitle='Choose where to install Alter Echo. A folder named "Alter Echo" '
                               "is made inside it. It needs about 8 GB.",
                     ulFlags=0x1 | 0x40)        # BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE
    shell32.SHBrowseForFolderW.restype = ctypes.c_void_p
    pidl = shell32.SHBrowseForFolderW(ctypes.byref(bi))
    if not pidl:
        return None
    ok = shell32.SHGetPathFromIDListW(ctypes.c_void_p(pidl), path)
    ole32.CoTaskMemFree(ctypes.c_void_p(pidl))
    return os.path.join(path.value, "Alter Echo") if ok else None


class OPENFILENAMEW(ctypes.Structure):
    _fields_ = [("lStructSize", wintypes.DWORD), ("hwndOwner", wintypes.HWND),
                ("hInstance", wintypes.HINSTANCE), ("lpstrFilter", ctypes.c_void_p),
                ("lpstrCustomFilter", ctypes.c_void_p), ("nMaxCustFilter", wintypes.DWORD),
                ("nFilterIndex", wintypes.DWORD), ("lpstrFile", ctypes.c_void_p),
                ("nMaxFile", wintypes.DWORD), ("lpstrFileTitle", ctypes.c_void_p),
                ("nMaxFileTitle", wintypes.DWORD), ("lpstrInitialDir", wintypes.LPCWSTR),
                ("lpstrTitle", wintypes.LPCWSTR), ("Flags", wintypes.DWORD),
                ("nFileOffset", wintypes.WORD), ("nFileExtension", wintypes.WORD),
                ("lpstrDefExt", wintypes.LPCWSTR), ("lCustData", wintypes.LPARAM),
                ("lpfnHook", ctypes.c_void_p), ("lpTemplateName", wintypes.LPCWSTR),
                ("pvReserved", ctypes.c_void_p), ("dwReserved", wintypes.DWORD),
                ("FlagsEx", wintypes.DWORD)]


def ask_iso():
    path = ctypes.create_unicode_buffer(1024)
    kinds = ctypes.create_unicode_buffer("Xbox disc image (*.iso)\0*.iso\0All files\0*.*\0")
    of = OPENFILENAMEW(lpstrFilter=ctypes.addressof(kinds), lpstrFile=ctypes.addressof(path),
                       nMaxFile=1024,
                       lpstrTitle="Your Alter Echo disc image (North American release)",
                       Flags=0x1000 | 0x800 | 0x8)      # file and path must exist, keep the folder
    of.lStructSize = ctypes.sizeof(of)
    return path.value if comdlg32.GetOpenFileNameW(ctypes.byref(of)) else None


# ---- the files, the build and the shortcut -----------------------------------

def copy_file(src, dst):
    """Leaves a file that is already the same as it was, time included, so an
    update over an earlier install compiles only what changed."""
    if not (os.path.isfile(dst) and filecmp.cmp(src, dst, shallow=False)):
        shutil.copyfile(src, dst)


def copy_files(inst):
    os.makedirs(inst, exist_ok=True)
    for part in PARTS:
        src = os.path.join(HERE, part)
        if os.path.isfile(src):
            copy_file(src, os.path.join(inst, part))
            continue
        for folder, _, names in os.walk(src):
            to = os.path.join(inst, os.path.relpath(folder, HERE))
            os.makedirs(to, exist_ok=True)
            for name in names:
                copy_file(os.path.join(folder, name), os.path.join(to, name))


def com_call(obj, index, *args):
    """Calls method number index of a COM object; raises OSError if it fails."""
    table = ctypes.cast(obj, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p)))[0]
    kinds = [type(a) for a in args]
    return ctypes.WINFUNCTYPE(ctypes.HRESULT, ctypes.c_void_p, *kinds)(table[index])(obj, *args)


def add_shortcut(exe, folder):
    def guid(text):
        return ctypes.create_string_buffer(uuid.UUID(text).bytes_le, 16)

    programs = ctypes.create_unicode_buffer(260)
    if shell32.SHGetFolderPathW(None, 2, None, 0, programs) != 0:       # CSIDL_PROGRAMS
        raise OSError("no Start Menu folder")
    link, file = ctypes.c_void_p(), ctypes.c_void_p()
    hr = ole32.CoCreateInstance(guid("00021401-0000-0000-C000-000000000046"), None, 1,
                                guid("000214F9-0000-0000-C000-000000000046"), ctypes.byref(link))
    if hr != 0:
        raise OSError("CoCreateInstance: 0x%08X" % (hr & 0xFFFFFFFF))
    text = ctypes.c_wchar_p
    com_call(link, 20, text(exe))                                       # SetPath
    com_call(link, 9, text(folder))                                     # SetWorkingDirectory
    com_call(link, 7, text("Alter Echo (static recompilation)"))        # SetDescription
    com_call(link, 0, ctypes.cast(guid("0000010B-0000-0000-C000-000000000046"), ctypes.c_void_p),
             ctypes.cast(ctypes.byref(file), ctypes.c_void_p))          # QueryInterface: IPersistFile
    com_call(file, 6, text(os.path.join(programs.value, "Alter Echo.lnk")), wintypes.BOOL(True))    # Save


def main():
    sys.stdout.reconfigure(errors="replace")    # as in bootstrap.py
    inst = iso = None
    shortcut, unpack_only = True, False
    args = sys.argv[1:]
    while args:
        a = args.pop(0).lower()
        if a == "/dir" and args:
            inst = os.path.abspath(args.pop(0))
        elif a == "/iso" and args:
            iso = os.path.abspath(args.pop(0))
        elif a == "/jobs" and args:
            os.environ["JOBS"] = args.pop(0)    # bootstrap.py and setup_game.py inherit it
        elif a == "/noshortcut":
            shortcut = False
        elif a == "/unpackonly":
            unpack_only = True
        else:
            print("unknown option: %s" % a)
            return 2
    quiet = inst is not None
    if quiet and not iso:
        print("Give both the install folder and the disc image: /dir <folder> /iso <image>.")
        return 2

    ole32.CoInitializeEx(None, 2)               # COINIT_APARTMENTTHREADED
    if not quiet:
        print("Answer the questions in the windows that open. Keep this window open: it shows "
              "the progress.\n")
        if message("This builds Alter Echo for your PC from your own disc image of the North "
                   "American Xbox release.\n\n"
                   "It downloads about 270 MB of free build tools (GCC, CMake, Ninja, capstone), "
                   "needs about 8 GB of disk space, and takes 15-30 minutes while it translates "
                   "and compiles the game.\n\nNo game files are included or downloaded.",
                   MB_OKCANCEL | MB_ICONINFORMATION) != IDOK:
            return 0
        inst = ask_folder()
        iso = iso or (inst and ask_iso())
        if not inst or not iso:
            return 0

    print("Copying the installer's files to %s" % inst)
    try:
        copy_files(inst)
    except OSError as e:
        print("Could not copy the installer's files: %s" % e)
        if not quiet:
            message("Could not copy the installer's files to\n%s\n\n%s" % (inst, e), MB_ICONERROR)
        return 1
    if unpack_only:
        return 0

    code = subprocess.call([os.path.join(inst, "python", "python.exe"), "-u",
                            os.path.join(inst, "bootstrap.py"), inst, iso], cwd=inst)
    if code != 0:
        if not quiet:
            message("The build stopped. What happened is in\n%s\\install.log\n\n"
                    "Running the installer again into the same folder carries on from "
                    "what is already downloaded." % inst, MB_ICONERROR)
        return code

    folder = os.path.join(inst, "alter-echo-recomp")
    exe = os.path.join(folder, "build-win", "alter_echo_recomp.exe")
    start = "Start it from the Start Menu (Alter Echo)."
    if shortcut:
        try:
            add_shortcut(exe, folder)
        except OSError as e:
            print("Could not add the Start Menu shortcut: %s" % e)
            start = "The Start Menu shortcut could not be added; start it with run.bat in\n%s" % folder
    if not quiet and message("Alter Echo is installed in\n%s\n\n%s\n\nPlay now?" % (inst, start),
                             MB_YESNO | MB_ICONINFORMATION) == IDYES:
        os.startfile(exe, cwd=folder)
    return 0


if __name__ == "__main__":
    sys.exit(main())
