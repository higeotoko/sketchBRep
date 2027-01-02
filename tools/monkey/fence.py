"""囲い：試すプログラムを、人の PC に触れない形で起動する（docs/lanes/monkeyprep1.md）。

Windows では 3 つを重ねる。どれも Windows 自身が断るので、押す物の選び方に穴があっても外へは出ない。
  1. 低い整合性レベルの権限で動かす：作業フォルダー（低い札を付ける）の外には書けない。
  2. ジョブ：クリップボードの読み書きと、ほかの窓への送り込みを断る。この道具が終われば中の物も終わる。メモリに上限。
  3. 画面は offscreen（窓を出さない Qt の口）か、人の見ていない別のデスクトップ。前に出ない、マウスもキーも取らない。
Windows 以外では 2 と 3 の代わりが無いので、画面は offscreen か人の用意した Xvfb だけ、書き込み先は gate.py の決まりだけになる。
"""
import ctypes
import os
import subprocess
import sys

WINDOWS = os.name == "nt"


def free_gb():
    """空きメモリ（GB）。分からなければ None。"""
    if not WINDOWS:
        try:
            with open("/proc/meminfo", encoding="ascii") as f:
                return next(int(l.split()[1]) for l in f if l.startswith("MemAvailable")) / 1048576
        except (OSError, StopIteration):
            return None

    class Status(ctypes.Structure):
        _fields_ = [("size", ctypes.c_uint32), ("load", ctypes.c_uint32)] + [(n, ctypes.c_uint64) for n in "abcdefg"]

    s = Status()
    s.size = ctypes.sizeof(s)
    return s.b / 2**30 if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(s)) else None


if WINDOWS:
    import msvcrt
    from ctypes import wintypes as w

    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    adv = ctypes.WinDLL("advapi32", use_last_error=True)
    u32 = ctypes.WinDLL("user32", use_last_error=True)

    class Startup(ctypes.Structure):
        _fields_ = [("cb", w.DWORD), ("r1", w.LPWSTR), ("desktop", w.LPWSTR), ("title", w.LPWSTR), ("x", w.DWORD), ("y", w.DWORD),
                    ("xs", w.DWORD), ("ys", w.DWORD), ("xc", w.DWORD), ("yc", w.DWORD), ("fill", w.DWORD), ("flags", w.DWORD),
                    ("show", w.WORD), ("r2", w.WORD), ("r3", ctypes.c_void_p), ("i", w.HANDLE), ("o", w.HANDLE), ("e", w.HANDLE)]

    class Made(ctypes.Structure):
        _fields_ = [("process", w.HANDLE), ("thread", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]

    class SidAttr(ctypes.Structure):
        _fields_ = [("sid", ctypes.c_void_p), ("attributes", w.DWORD)]

    class Security(ctypes.Structure):
        _fields_ = [("size", w.DWORD), ("descriptor", ctypes.c_void_p), ("inherit", w.BOOL)]

    class Limits(ctypes.Structure):  # JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        _fields_ = [("perProcess", ctypes.c_int64), ("perJob", ctypes.c_int64), ("flags", w.DWORD), ("minSet", ctypes.c_size_t),
                    ("maxSet", ctypes.c_size_t), ("active", w.DWORD), ("affinity", ctypes.c_size_t), ("priority", w.DWORD),
                    ("scheduling", w.DWORD), ("io", ctypes.c_uint64 * 6), ("processMemory", ctypes.c_size_t),
                    ("jobMemory", ctypes.c_size_t), ("peakProcess", ctypes.c_size_t), ("peakJob", ctypes.c_size_t)]

    class Memory(ctypes.Structure):  # PROCESS_MEMORY_COUNTERS_EX
        _fields_ = [("cb", w.DWORD), ("faults", w.DWORD)] + [(n, ctypes.c_size_t) for n in
                                                             ("peakSet", "set", "a", "b", "c", "d", "page", "peakPage", "private")]

    for f in (k32.GetCurrentProcess, k32.CreateJobObjectW, k32.OpenProcess):
        f.restype = w.HANDLE
    k32.CreateJobObjectW.argtypes = [ctypes.c_void_p, w.LPCWSTR]
    k32.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]
    k32.QueryInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD, ctypes.c_void_p]
    k32.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    k32.ResumeThread.argtypes = [w.HANDLE]
    k32.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    k32.GetExitCodeProcess.argtypes = [w.HANDLE, ctypes.POINTER(w.DWORD)]
    k32.TerminateJobObject.argtypes = [w.HANDLE, w.UINT]
    k32.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    k32.CloseHandle.argtypes = [w.HANDLE]
    k32.K32GetProcessMemoryInfo.argtypes = [w.HANDLE, ctypes.c_void_p, w.DWORD]
    k32.LocalFree.argtypes = [ctypes.c_void_p]
    adv.OpenProcessToken.argtypes = [w.HANDLE, w.DWORD, ctypes.POINTER(w.HANDLE)]
    adv.DuplicateTokenEx.argtypes = [w.HANDLE, w.DWORD, ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.POINTER(w.HANDLE)]
    adv.ConvertStringSidToSidW.argtypes = [w.LPCWSTR, ctypes.POINTER(ctypes.c_void_p)]
    adv.SetTokenInformation.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]
    adv.CreateProcessAsUserW.argtypes = [w.HANDLE, w.LPCWSTR, w.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, w.BOOL, w.DWORD,
                                         ctypes.c_void_p, w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p]
    adv.ConvertStringSecurityDescriptorToSecurityDescriptorW.argtypes = [w.LPCWSTR, w.DWORD, ctypes.POINTER(ctypes.c_void_p), ctypes.c_void_p]
    u32.CreateDesktopW.argtypes = [w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
    u32.CreateDesktopW.restype = w.HANDLE
    u32.CloseDesktop.argtypes = [w.HANDLE]

    def need(ok, what):
        if not ok:
            raise OSError(f"囲いを作れません（{what}：{ctypes.WinError(ctypes.get_last_error())}）。囲い無しでは起動しません")
        return ok

    # HANDLES | READCLIPBOARD | WRITECLIPBOARD | SYSTEMPARAMETERS | DISPLAYSETTINGS | GLOBALATOMS | DESKTOP | EXITWINDOWS
    UI_LIMITS = 0xFF

    def low_token():
        mine, low = w.HANDLE(), w.HANDLE()
        need(adv.OpenProcessToken(k32.GetCurrentProcess(), 0x0002 | 0x0008 | 0x0001 | 0x0080, ctypes.byref(mine)), "OpenProcessToken")
        need(adv.DuplicateTokenEx(mine, 0x02000000, None, 2, 1, ctypes.byref(low)), "DuplicateTokenEx")
        k32.CloseHandle(mine)
        sid = ctypes.c_void_p()
        need(adv.ConvertStringSidToSidW("S-1-16-4096", ctypes.byref(sid)), "SID")
        label = SidAttr(sid, 0x20)
        need(adv.SetTokenInformation(low, 25, ctypes.byref(label), ctypes.sizeof(label)), "整合性レベル")
        k32.LocalFree(sid)
        return low


def open_folder(path):
    """作業フォルダーを作り、中だけを「低い権限でも書ける」にする。"""
    os.makedirs(path, exist_ok=True)
    if WINDOWS:
        r = subprocess.run(["icacls", path, "/setintegritylevel", "(OI)(CI)L"], capture_output=True, creationflags=0x08000000)
        if r.returncode:
            raise OSError("作業フォルダーに札を付けられません：" + r.stdout.decode("cp932", "replace") + r.stderr.decode("cp932", "replace"))


class Fenced:
    """囲いの中の 1 つのプログラム。stdin と stdout は画面の無い時（pipes=True）だけつなぐ。"""

    def __init__(self, args, folder, env, pipes=False, desktop="", memory_gb=6):
        self.folder, self.desktop = folder, None
        self.err = open(os.path.join(folder, "stderr.txt"), "ab")
        full = dict(os.environ)
        for k in [k for k in full if k.startswith("SBR_")]:
            del full[k]
        full.update(TMP=folder, TEMP=folder, TMPDIR=folder)
        full.update(env)
        if not WINDOWS:
            self.p = subprocess.Popen(args, cwd=folder, env=full, stdin=subprocess.PIPE if pipes else subprocess.DEVNULL,
                                      stdout=subprocess.PIPE if pipes else subprocess.DEVNULL, stderr=self.err)
            self.stdin, self.stdout, self.pid = self.p.stdin, self.p.stdout, self.p.pid
            return
        self.job = need(k32.CreateJobObjectW(None, None), "ジョブ")
        ui = w.DWORD(UI_LIMITS)
        need(k32.SetInformationJobObject(self.job, 4, ctypes.byref(ui), 4), "クリップボードの断り")
        lim = Limits()
        lim.flags, lim.jobMemory = 0x2000 | 0x200 | 0x400, int(memory_gb * 2**30)  # KILL_ON_JOB_CLOSE, JOB_MEMORY, DIE_ON_UNHANDLED
        need(k32.SetInformationJobObject(self.job, 9, ctypes.byref(lim), ctypes.sizeof(lim)), "ジョブの上限")
        start = Startup()
        start.cb = ctypes.sizeof(start)
        start.flags, start.show = 0x100 | 0x1, 0  # STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW, SW_HIDE
        if desktop:
            sd = ctypes.c_void_p()
            need(adv.ConvertStringSecurityDescriptorToSecurityDescriptorW("D:(A;;GA;;;OW)S:(ML;;NW;;;LW)", 1, ctypes.byref(sd), None), "札")
            sa = Security(ctypes.sizeof(Security), sd, False)
            self.desktop = need(u32.CreateDesktopW(desktop, None, None, 0, 0x10000000, ctypes.byref(sa)), "別のデスクトップ")
            k32.LocalFree(sd)
            start.desktop = desktop
        mine, theirs = [], []
        if pipes:
            (r0, w0), (r1, w1) = os.pipe(), os.pipe()
            mine, theirs = [w0, r1], [r0, w1]
        else:
            nul = os.open(os.devnull, os.O_RDWR)
            theirs = [nul, nul]
        handles = [msvcrt.get_osfhandle(f) for f in theirs] + [msvcrt.get_osfhandle(self.err.fileno())]
        for h in handles:
            os.set_handle_inheritable(h, True)
        start.i, start.o, start.e = handles
        block = ctypes.create_unicode_buffer("".join(f"{k}={v}\0" for k, v in sorted(full.items(), key=lambda t: t[0].upper())) + "\0")
        made = Made()
        token = low_token()
        ok = adv.CreateProcessAsUserW(token, None, ctypes.create_unicode_buffer(subprocess.list2cmdline(args)), None, None, True,
                                      0x4 | 0x400 | 0x08000000, block, folder, ctypes.byref(start), ctypes.byref(made))  # SUSPENDED, UNICODE, NO_WINDOW
        error = ctypes.get_last_error()
        k32.CloseHandle(token)
        for h in handles:
            os.set_handle_inheritable(h, False)
        for f in set(theirs):
            os.close(f)
        ctypes.set_last_error(error)
        need(ok, "起動 " + os.path.basename(args[0]))
        self.process, self.pid = made.process, made.pid
        if not k32.AssignProcessToJobObject(self.job, made.process):
            k32.TerminateProcess(made.process, 1)
            need(False, "ジョブに入れる")
        k32.ResumeThread(made.thread)
        k32.CloseHandle(made.thread)
        self.stdin = os.fdopen(mine[0], "wb", 0) if pipes else None
        self.stdout = os.fdopen(mine[1], "rb") if pipes else None

    def poll(self):
        """終わっていれば終わりの番号、動いていれば None。"""
        if not WINDOWS:
            return self.p.poll()
        if k32.WaitForSingleObject(self.process, 0) != 0:
            return None
        code = w.DWORD()
        k32.GetExitCodeProcess(self.process, ctypes.byref(code))
        return code.value

    def memory_mb(self):
        if not WINDOWS:
            try:
                with open(f"/proc/{self.pid}/status", encoding="ascii", errors="replace") as f:
                    return next((int(l.split()[1]) for l in f if l.startswith("VmRSS")), 0) / 1024
            except OSError:
                return 0
        m = Memory()
        m.cb = ctypes.sizeof(m)
        return m.private / 2**20 if k32.K32GetProcessMemoryInfo(self.process, ctypes.byref(m), m.cb) else 0

    def heap_mb(self):
        """heap で使っている量（MB）。private は描画ドライバーの分で 100 MB ずつ上下するので、残る物はこちらで見る。
        Toolhelp と同じ ntdll の口（公の説明は無い。Windows 11、x64 で確かめた）。読めなければ None。"""
        if not WINDOWS or ctypes.sizeof(ctypes.c_void_p) != 8:
            return None
        nt = ctypes.WinDLL("ntdll")
        nt.RtlCreateQueryDebugBuffer.restype = ctypes.c_void_p
        nt.RtlCreateQueryDebugBuffer.argtypes = [ctypes.c_ulong, ctypes.c_ubyte]
        nt.RtlQueryProcessDebugInformation.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_void_p]
        nt.RtlDestroyQueryDebugBuffer.argtypes = [ctypes.c_void_p]
        buffer = nt.RtlCreateQueryDebugBuffer(0, 0)
        if not buffer:
            return None
        try:
            if nt.RtlQueryProcessDebugInformation(self.pid, 4, buffer):
                return None
            at = ctypes.c_uint64.from_address(buffer + 0x70).value
            count = ctypes.c_uint32.from_address(at).value if at else 0
            return sum(ctypes.c_uint64.from_address(at + 8 + 0x60 * i + 0x10).value for i in range(count)) / 2**20 if 0 < count < 1000 else None
        finally:
            nt.RtlDestroyQueryDebugBuffer(buffer)

    def clipboard_refused(self):
        if not WINDOWS:
            return False
        ui = w.DWORD()
        return bool(k32.QueryInformationJobObject(self.job, 4, ctypes.byref(ui), 4, None)) and ui.value & 6 == 6

    def stop(self):
        """この道具が始めた物だけを終わらせる（ジョブの中、または自分の子）。"""
        if WINDOWS:
            if self.process:
                k32.TerminateJobObject(self.job, 1)
                k32.WaitForSingleObject(self.process, 5000)
                k32.CloseHandle(self.process)
                k32.CloseHandle(self.job)
                self.process = None
            if self.desktop:
                u32.CloseDesktop(self.desktop)
                self.desktop = None
        elif self.p.poll() is None:
            self.p.kill()
            self.p.wait()
        for f in (self.stdin, self.stdout, self.err):
            try:
                if f:
                    f.close()
            except OSError:
                pass
