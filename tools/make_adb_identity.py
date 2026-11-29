#!/usr/bin/env python3
"""Writes dock/firmware/pio_src/openremote_dock_adb_identity.h if it is missing.

The dock signs in to Android TV devices (ADB) with its own RSA key. The key is
private, so the header is not in the repository and a fresh clone cannot build
the dock without one. This makes a new identity. A dock built with a new one has
to be approved again on any Android TV it reads from. Needs openssl.
"""
import base64, pathlib, struct, subprocess, tempfile

root = pathlib.Path(__file__).resolve().parent.parent
target = root / "dock/firmware/pio_src/openremote_dock_adb_identity.h"

def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True).stdout

def main():
    if target.exists():
        print("keeping the existing", target.name)
        return
    with tempfile.TemporaryDirectory() as folder:
        key = pathlib.Path(folder) / "key.pem"
        run("openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt",
            "rsa_keygen_bits:2048", "-out", str(key))
        cert = run("openssl", "req", "-new", "-x509", "-key", str(key),
                   "-days", "3650", "-subj", "/CN=openremote-dock")
        modulus = int(run("openssl", "rsa", "-in", str(key), "-noout",
                          "-modulus").strip().split("=", 1)[1], 16)
        private = key.read_text()
    # Android's public key layout: word count, -1/n mod 2^32, n, R^2 mod n, e.
    n0inv = (-pow(modulus, -1, 1 << 32)) % (1 << 32)
    rr = pow(1 << 2048, 2, modulus)
    blob = (struct.pack("<II", 64, n0inv) + modulus.to_bytes(256, "little") +
            rr.to_bytes(256, "little") + struct.pack("<I", 65537))
    public = base64.b64encode(blob).decode() + " openremote@dock"

    def literal(name, text):
        return f'static const char {name}[] = R"PEM({text})PEM";\n'

    target.write_text("#pragma once\n" +
                      literal("OPENREMOTE_DOCK_ADB_PRIVATE_KEY", private) +
                      literal("OPENREMOTE_DOCK_ADB_CERTIFICATE", cert) +
                      literal("OPENREMOTE_DOCK_ADB_PUBLIC_KEY", public))
    print("wrote", target)

if __name__ == "__main__":
    main()
