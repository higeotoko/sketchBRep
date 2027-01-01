"""画面アプリ（Xvfb）を自分だけの設定・復旧フォルダで起動し、アプリの口（ローカルソケット）へ命令を送る。"""
import getpass, json, os, socket, subprocess, tempfile, time

APP = os.environ.get("SBR_APP", "build/src/app/SketchBRep")


class App:
    def __init__(self, *args, home=None, settings="", ai=True, prefix=()):
        self.home = home or tempfile.mkdtemp(prefix="sbr-fc1-")
        conf = os.path.join(self.home, "config")
        os.makedirs(conf, exist_ok=True)
        self.recovery = os.path.join(self.home, "recovery")
        self.name = "fc1-" + os.path.basename(self.home)
        env = dict(os.environ, HOME=self.home, XDG_CONFIG_HOME=conf, XDG_DATA_HOME=self.home, XDG_RUNTIME_DIR=self.home,
                   SBR_RECOVERY_DIR=self.recovery, SBR_AI_BRIDGE_NAME=self.name, SBR_TILES_OFFLINE="1",
                   SBR_ENERGY_API_URL="http://127.0.0.1:9/", SBR_ENERGY_HOUSE_API_URL="http://127.0.0.1:9/")
        self.p = subprocess.Popen([*prefix, APP, *(["--ai"] if ai else []), *args], env=env,
                                  stdout=subprocess.DEVNULL, stderr=open(os.path.join(self.home, "stderr.txt"), "a"))
        self.s = None
        for _ in range(150):
            for path in (os.path.join(tempfile.gettempdir(), self.name), os.path.join(self.home, self.name)):
                try:
                    s = socket.socket(socket.AF_UNIX); s.connect(path); self.s = s; break
                except OSError:
                    pass
            if self.s: break
            if self.p.poll() is not None: raise RuntimeError(f"アプリが終わった {self.p.returncode}")
            time.sleep(0.2)
        if not self.s: raise RuntimeError("つながらない")
        self.f = self.s.makefile("rb")

    def call(self, command, /, **args):
        self.s.sendall((json.dumps({"command": command, "args": args}) + "\n").encode())
        line = self.f.readline()
        if not line: raise RuntimeError(f"切れた（{command}）exit={self.p.poll()}")
        return json.loads(line)

    def kill(self):
        self.p.kill(); self.p.wait()
