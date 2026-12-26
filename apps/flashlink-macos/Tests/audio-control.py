"""Exercise the player's real TLS control client against a local paired host."""
import hashlib
import os
from pathlib import Path
import socket
import ssl
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
app = root / ".moonlight/source/app"


def exercise(tls, mode, pin, expected, status):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen()
        listener.settimeout(6)
        env = dict(os.environ, FLASHLINK_HOST_FINGERPRINT=pin, QT_SSL_USE_TEMPORARY_KEYCHAIN="1")
        with subprocess.Popen(["./check", str(listener.getsockname()[1]), mode], env=env) as child:
            session = None
            for seq, phase in enumerate(expected, 1):
                connection, _ = listener.accept()
                connection.settimeout(4)
                try:
                    with tls.wrap_socket(connection, server_side=True) as stream:
                        line = stream.makefile("rb").readline(128)
                        if mode == "bad-pin":
                            assert not line
                            continue
                        fields = line.decode().split()
                        session = session or int(fields[1])
                        assert session > 0
                        assert line == f"FLASHLINK_STREAM/2 {session} {seq} {phase} controller mute 0 0\n".encode(), line
                        stream.sendall(b"NO\n" if mode == "reject" else b"OK\n")
                except (ssl.SSLError, ConnectionResetError):
                    if mode != "bad-pin":
                        raise
            assert child.wait(timeout=6) == status


with tempfile.TemporaryDirectory() as directory:
    os.chdir(directory)
    flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "Qt6Network"], text=True).split()
    subprocess.run(["clang++", "-std=c++17", "-I", app, "-I", root / "patches",
                    root / "Tests/audio-control.cpp", app / "backend/nvaddress.cpp",
                    *flags, "-Wl,-rpath," + flags[0][2:], "-o", "check"], check=True)
    for name in ("client", "host"):
        subprocess.run(["openssl", "req", "-newkey", "rsa:2048", "-nodes", "-x509",
                        "-days", "1", "-subj", f"/CN={name}", "-keyout", name + ".key",
                        "-out", name + ".pem"], check=True, stderr=subprocess.PIPE)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain("host.pem", "host.key")
    context.verify_mode = ssl.CERT_REQUIRED
    context.load_verify_locations("client.pem")
    fingerprint = hashlib.sha256(ssl.PEM_cert_to_DER_cert(Path("host.pem").read_text())).hexdigest()
    exercise(context, "live", fingerprint, ["prepare", "live", "live", "end"], 0)
    exercise(context, "abort", fingerprint, ["prepare", "cancel"], 0)
    exercise(context, "reject", fingerprint, ["prepare", "cancel"], 2)
    exercise(context, "bad-pin", "0" * 64, [None, None], 2)
    print("Audio control checks passed")
