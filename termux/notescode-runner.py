import codecs
import hmac
import json
import os
import re
import shutil
import signal
import socket
import socketserver
import subprocess
import sys
import tempfile
import threading
import time

HOST = "127.0.0.1"
PORT = 8765
TOKEN = ""


def find(*names):
    for name in names:
        path = shutil.which(name)
        if path:
            return path
    return None


def java_main_class(base, source):
    match = re.search(r"^\s*package\s+([A-Za-z_][\w.]*)\s*;", source, re.MULTILINE)
    return match.group(1) + "." + base if match else base


def make_plan(lang, name, source, workdir):
    path = os.path.join(workdir, name)
    base = os.path.splitext(name)[0]

    if lang == "py":
        python = find("python3", "python")
        if not python:
            return None, "python not found. In Termux run: pkg install python"
        return [([python, "-u", path], False)], None

    if lang in ("c", "cpp"):
        cpp = lang == "cpp"
        compiler = find("clang++", "g++", "c++") if cpp else find("clang", "gcc", "cc")
        if not compiler:
            return None, "compiler not found. In Termux run: pkg install clang"
        exe = os.path.join(workdir, "program")
        command = [compiler, "-std=c++17" if cpp else "-std=c11", "-Wall", "-Wextra", path, "-o", exe]
        if not cpp:
            command.append("-lm")
        return [(command, True), ([exe], False)], None

    if lang == "java":
        javac = find("javac")
        java = find("java")
        if not javac or not java:
            return None, "JDK not found. In Termux run: pkg install openjdk-17"
        classes = os.path.join(workdir, "classes")
        os.makedirs(classes, exist_ok=True)
        build = [javac, "-encoding", "UTF-8", "-d", classes, path]
        run = [java, "-Dfile.encoding=UTF-8", "-Dstdout.encoding=UTF-8", "-Dstderr.encoding=UTF-8",
               "-Dsun.stdout.encoding=UTF-8", "-Dsun.stderr.encoding=UTF-8",
               "-cp", classes, java_main_class(base, source)]
        return [(build, True), (run, False)], None

    return None, "Don't know how to run this language: " + str(lang)


class Session:
    def __init__(self, sock):
        self.sock = sock
        self.lock = threading.Lock()
        self.proc = None
        self.stopped = False

    def send(self, **message):
        data = (json.dumps(message, ensure_ascii=False) + "\n").encode("utf-8")
        with self.lock:
            try:
                self.sock.sendall(data)
            except OSError:
                self.stopped = True
                self.kill()

    def kill(self):
        proc = self.proc
        if proc is not None and proc.poll() is None:
            try:
                os.killpg(proc.pid, signal.SIGKILL)
            except OSError:
                pass

    def listen(self, rfile):
        while True:
            try:
                line = rfile.readline()
            except OSError:
                break
            if not line:
                break
            try:
                message = json.loads(line)
            except ValueError:
                continue
            kind = message.get("type")
            proc = self.proc
            if kind == "input" and proc is not None and proc.stdin:
                try:
                    proc.stdin.write(message.get("text", "").encode("utf-8"))
                    proc.stdin.flush()
                except OSError:
                    pass
            elif kind == "eof" and proc is not None and proc.stdin:
                try:
                    proc.stdin.close()
                except OSError:
                    pass
            elif kind == "stop":
                self.stopped = True
                self.kill()
        self.stopped = True
        self.kill()

    def pump(self, stream, is_error):
        decoder = codecs.getincrementaldecoder("utf-8")("replace")
        fd = stream.fileno()
        while True:
            try:
                chunk = os.read(fd, 4096)
            except OSError:
                break
            if not chunk:
                break
            text = decoder.decode(chunk)
            if text:
                self.send(type="out", text=text, error=is_error)
        tail = decoder.decode(b"", final=True)
        if tail:
            self.send(type="out", text=tail, error=is_error)

    def run_step(self, command, is_build, workdir):
        shown = " ".join(command).replace(workdir, ".")
        self.send(type="info", text="$ " + shown)
        env = dict(os.environ)
        env["PYTHONUTF8"] = "1"
        env["PYTHONIOENCODING"] = "utf-8"
        env["PYTHONUNBUFFERED"] = "1"
        started = time.time()
        try:
            self.proc = subprocess.Popen(command, cwd=workdir, env=env, stdin=subprocess.PIPE,
                                         stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                         start_new_session=True)
        except OSError as error:
            self.send(type="info", text='Could not start "%s": %s' % (command[0], error))
            return False
        if self.stopped:
            self.kill()
        readers = [threading.Thread(target=self.pump, args=(self.proc.stdout, False)),
                   threading.Thread(target=self.pump, args=(self.proc.stderr, True))]
        for reader in readers:
            reader.start()
        code = self.proc.wait()
        for reader in readers:
            reader.join(2)
        seconds = time.time() - started

        if self.stopped:
            self.send(type="info", text="Stopped by user (%.2f s)." % seconds)
            return False
        if code < 0:
            self.send(type="info", text="The program crashed (%.2f s)." % seconds)
            return False
        if code != 0:
            if is_build:
                self.send(type="info", text="Build failed with exit code %d." % code)
            else:
                self.send(type="info", text="Process finished with exit code %d (%.2f s)." % (code, seconds))
            return False
        if is_build:
            self.send(type="info", text="Build succeeded.")
        else:
            self.send(type="info", text="Process finished with exit code 0 (%.2f s)." % seconds)
        return True

    def execute(self, message):
        success = False
        try:
            name = os.path.basename(str(message.get("name", ""))) or "main"
            source = str(message.get("source", ""))
            with tempfile.TemporaryDirectory(prefix="notescode-") as workdir:
                with open(os.path.join(workdir, name), "w", encoding="utf-8", newline="") as file:
                    file.write(source)
                steps, error = make_plan(message.get("lang"), name, source, workdir)
                if error:
                    self.send(type="info", text=error)
                else:
                    success = True
                    for command, is_build in steps:
                        if not self.run_step(command, is_build, workdir):
                            success = False
                            break
        finally:
            self.send(type="done", success=success)
            try:
                self.sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass


class Handler(socketserver.StreamRequestHandler):
    def handle(self):
        session = Session(self.request)
        first = self.rfile.readline(16 * 1024 * 1024)
        try:
            message = json.loads(first)
        except ValueError:
            return
        token = str(message.get("token", ""))
        if not hmac.compare_digest(token.encode("utf-8"), TOKEN.encode("utf-8")):
            session.send(type="info", text="Wrong token. Copy the start command from Run > Set up Termux again.")
            session.send(type="done", success=False)
            return
        kind = message.get("type")
        if kind == "ping":
            session.send(type="pong")
            return
        if kind != "run":
            return
        worker = threading.Thread(target=session.execute, args=(message,))
        worker.start()
        session.listen(self.rfile)
        worker.join()


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


def main():
    global TOKEN
    TOKEN = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("NOTESCODE_TOKEN", "")
    if not TOKEN:
        print("Usage: python notescode-runner.py <token>")
        sys.exit(1)
    with Server((HOST, PORT), Handler) as server:
        print("NotesCode runner is listening on %s:%d. Leave this window open." % (HOST, PORT))
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
