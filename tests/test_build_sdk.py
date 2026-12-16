"""验证 PowerShell 在 PATH 有多个 python.exe 时只执行一次 SDK 导出。"""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


REPOSITORY = Path(__file__).resolve().parents[1]
POWERSHELL = shutil.which("powershell.exe") or shutil.which("pwsh")
BUILD_SCRIPT_TIMEOUT_SECONDS = 30


@unittest.skipUnless(POWERSHELL, "需要 PowerShell")
class BuildSdkTest(unittest.TestCase):
    def test_multiple_python_paths(self):
        with tempfile.TemporaryDirectory(prefix="shotlet sdk ") as temporary:
            root = Path(temporary)
            shutil.copyfile(REPOSITORY / "build.ps1", root / "build.ps1")
            for header in ("imgui/imgui.h", "sdl3/include/SDL3/SDL.h"):
                (root / header).parent.mkdir(parents=True)
                (root / header).touch()
            # 只验证脚本分发，不触发真实编译或覆盖已有 SDK。
            (root / "scripts").mkdir()
            (root / "scripts/export-capture-sdk.py").write_text(
                "with open('calls', 'a') as log: log.write('export\\n')\n", encoding="utf-8")

            # 第一个同名程序能启动但不接受 Python 参数，第二个才是当前解释器。
            invalid = root / "invalid python"
            invalid.mkdir()
            shutil.copy(shutil.which("where.exe" if os.name == "nt" else "false"), invalid / "python.exe")
            valid = Path(sys.executable).parent
            if os.name != "nt":
                valid = root / "valid python"
                valid.mkdir()
                (valid / "python.exe").symlink_to(sys.executable)
            env = dict(os.environ, PATH=os.pathsep.join(map(str, (invalid, valid))))
            result = subprocess.run(
                [POWERSHELL, "-NoProfile", "-NonInteractive", "-File", "./build.ps1", "--sdk"],
                cwd=root, env=env, capture_output=True, stdin=subprocess.DEVNULL,
                timeout=BUILD_SCRIPT_TIMEOUT_SECONDS)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual((root / "calls").read_text().splitlines(), ["export"])


if __name__ == "__main__":
    unittest.main()
