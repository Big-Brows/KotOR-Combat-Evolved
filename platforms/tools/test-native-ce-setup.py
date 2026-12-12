"""Check native setup with synthetic source data and a real xdelta3 round trip."""
import importlib
from io import BytesIO
import os
import sys
from pathlib import Path
import shutil
import subprocess
import tempfile

setup = importlib.import_module("setup-native-ce")


def main():
    decoder = shutil.which("xdelta3")
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary).resolve()
        game, jka, data, profile = (root / name for name in ("game", "jka", "data", "profile"))
        for folder in (game, jka, data):
            folder.mkdir()
        source, target = game / "source", root / "target"
        old, new = b"synthetic base" * 1024, b"synthetic base" * 1000 + b"test change"
        source.write_bytes(old)
        target.write_bytes(new)
        patch = data / "00000.vcdiff"
        subprocess.run([decoder, "-e", "-A", "-s", str(source), str(target), str(patch)], check=True)
        (data / "sources.tsv").write_text(f"K\tsource\t0\t{len(old)}\t{setup.digest(old)}\n")
        manifest = data / "patches.tsv"
        manifest.write_text(f"override/test.mdl\t0\t{patch.name}\t{setup.digest(new)}\n")
        roots = {"K": game, "J": jka}
        setup.prepare(data, profile, roots, decoder)
        asset = profile / "override/test.mdl"
        assert asset.read_bytes() == new
        save = profile / "existing-save"
        save.write_text("keep")
        setup.prepare(data, profile, roots, decoder)
        assert save.read_text() == "keep" and source.read_bytes() == old
        setup.prepare(data, profile, roots, decoder, lazy_models=True)
        descriptor = asset.read_bytes()
        assert descriptor.startswith(setup.MODEL_MAGIC) and len(descriptor) < 128
        setup.prepare(data, profile, roots, decoder, lazy_models=True)
        assert asset.read_bytes() == descriptor and save.read_text() == "keep"
        output = BytesIO()
        setup.decode_model(descriptor.decode(), data, roots, decoder, output)
        assert output.getvalue() == new
        if os.name == "posix":
            tools = Path(__file__).resolve().parent
            probe = root / "model-check"
            subprocess.run(["c++", "-std=c++11", "-pthread", "-DK2P_NATIVE_LAZY_MODELS",
                            str(tools / "native-ce-model-check.cpp"),
                            str(tools.parent / "shim/native_lazy_model.cpp"), "-o", str(probe)], check=True)
            env = dict(os.environ, K1_NATIVE_PYTHON=sys.executable, K1_NATIVE_MODEL_HELPER=str(tools / "setup-native-ce.py"),
                       K2_ASSET_DIR=str(game), K1_NATIVE_JKA_DIR=str(jka), K1_NATIVE_PATCH_DIR=str(data),
                       K1_NATIVE_MODEL_CACHE=str(root))
            subprocess.run([str(probe), str(asset), str(target)], env=env, check=True)
        source.write_bytes(b"wrong source")
        try:
            setup.prepare(data, profile, roots, decoder)
        except ValueError:
            pass
        else:
            raise AssertionError("Wrong source accepted")
        assert asset.read_bytes() == descriptor
    print("Native setup round trip, repeat setup, and wrong-source rejection passed.")


if __name__ == "__main__":
    main()
