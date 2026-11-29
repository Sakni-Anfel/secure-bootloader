import os
import subprocess
import sys

REPO_URL = "https://github.com/Sakni-Anfel/secure-bootloader.git"
COMMIT_MSG = "Initial commit: STM32F401 secure CAN UDS OTA bootloader"

def run(cmd):
    print(f"\n>>> Running: {' '.join(cmd)}")
    res = subprocess.run(cmd)
    if res.returncode != 0:
        print(f"Command failed with exit code {res.returncode}")
        sys.exit(res.returncode)

def main():
    # 1. Create/update .gitignore so private keys & build outputs aren't pushed
    gitignore_entries = ["*.pem", "Debug/", "Release/"]
    existing = []
    if os.path.exists(".gitignore"):
        with open(".gitignore", "r", encoding="utf-8") as f:
            existing = [line.strip() for line in f]

    with open(".gitignore", "a", encoding="utf-8") as f:
        for entry in gitignore_entries:
            if entry not in existing:
                f.write(entry + "\n")
    print("Updated .gitignore (*.pem, Debug/, Release/)")

    # 2. Initialize repo, stage files, commit, and configure remote
    if not os.path.exists(".git"):
        run(["git", "init"])

    run(["git", "add", "."])
    run(["git", "commit", "-m", COMMIT_MSG])
    run(["git", "branch", "-M", "main"])

    # Set or update origin remote safely
    remotes = subprocess.run(["git", "remote"], capture_output=True, text=True).stdout.split()
    if "origin" in remotes:
        run(["git", "remote", "set-url", "origin", REPO_URL])
    else:
        run(["git", "remote", "add", "origin", REPO_URL])

    # 3. Push to GitHub
    run(["git", "push", "-u", "origin", "main"])
    print("\nDone! Repository successfully pushed to GitHub.")

if __name__ == "__main__":
    main()
