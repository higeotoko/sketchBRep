"""sbr_cli --mcp を 1 つ動かして命令を送る小さな台本（点検用）。"""
import json, os, subprocess

CLI = os.environ.get("SBR_CLI", "build/tools/cli/sbr_cli")


class Mcp:
    def __init__(self, open_path=None):
        args = [CLI, "--mcp"] + (["--open", open_path] if open_path else [])
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, text=True)
        self.n = 0
        self.rpc("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                "clientInfo": {"name": "fatalcheck1", "version": "1"}})

    def rpc(self, method, params):
        self.n += 1
        self.p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.n, "method": method, "params": params}) + "\n")
        self.p.stdin.flush()
        line = self.p.stdout.readline()
        if not line:
            raise RuntimeError(f"sbr_cli が終わった（exit {self.p.wait()}）: {method} {str(params)[:200]}")
        return json.loads(line)

    def call(self, name, /, **args):
        """(成功か, 答え)"""
        r = self.rpc("tools/call", {"name": name, "arguments": args})
        if "error" in r:
            return False, r["error"]
        text = "".join(c.get("text", "") for c in r["result"]["content"])
        try:
            value = json.JSONDecoder().raw_decode(text)[0]  # 後ろに言葉の注が付く事がある
        except ValueError:
            value = text
        return not r["result"].get("isError", False), value

    def must(self, name, /, **args):
        ok, v = self.call(name, **args)
        if not ok:
            raise RuntimeError(f"{name}: {v}")
        return v

    def close(self):
        self.p.stdin.close()
        self.p.wait()
