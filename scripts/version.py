import subprocess

Import("env")

version = env.GetProjectOption("custom_fw_version")
try:
    short_hash = (
        subprocess.check_output(
            ["git", "rev-parse", "--short=7", "HEAD"],
            cwd=env.subst("$PROJECT_DIR"),
            stderr=subprocess.DEVNULL,
        )
        .decode()
        .strip()
    )
    fw = f"{version}+{short_hash}" if short_hash else version
except (OSError, subprocess.CalledProcessError):
    fw = version

env.Append(CPPDEFINES=[("OLVAR_FW_VERSION", env.StringifyMacro(fw))])
