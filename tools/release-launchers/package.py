"""Stage the double-click and command-line entry points in a desktop package."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess


def stage(platform, destination):
    source = Path(__file__).resolve().parent
    destination = destination.resolve()
    destination.mkdir(parents=True, exist_ok=True)
    if platform == "windows":
        compiler = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework/v4.0.30319/csc.exe"
        subprocess.run([str(compiler), "/nologo", "/target:winexe", "/platform:anycpu",
                        "/optimize+", "/reference:System.Windows.Forms.dll",
                        "/out:" + str(destination / "play.exe"), str(source / "Play.cs")],
                       check=True)
        shutil.copyfile(source / "play.cmd", destination / "play.cmd")
    else:
        for name in ("play.sh", "play.desktop"):
            path = destination / name
            shutil.copyfile(source / name, path)
            path.chmod(0o755)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("windows", "linux"))
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    stage(args.platform, args.destination)
