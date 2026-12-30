"""Opt-in, repository-local, non-interactive publish on main after git commit."""
import argparse
from datetime import datetime
import os
from pathlib import Path
import subprocess
import sys

URL = "https://github.com/ma1tre2/h747Industry.git"
REF = "refs/heads/main"
HOOK = b'#!/bin/sh\nexec python .git/hooks/h747-sync.py --background\n'


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--install", action="store_true")
    mode.add_argument("--disable", action="store_true")
    mode.add_argument("--background", action="store_true")
    mode.add_argument("--now", action="store_true")
    args = parser.parse_args()
    if not Path(".git").is_dir():
        raise SystemExit("Run from the primary worktree root")
    local = Path(".git")
    if args.disable:
        subprocess.run(["git", "config", "--local", "h747.autopush", "false"], check=True)
        return
    if args.install:
        if subprocess.run(["git", "config", "--get", "core.hooksPath"]).returncode == 0:
            raise SystemExit("Existing hooksPath: integrate manually")
        hooks = local / "hooks"
        hooks.mkdir(exist_ok=True)
        hook = hooks / "post-commit"
        helper = hooks / "h747-sync.py"
        if hook.exists() and hook.read_bytes() != HOOK:
            raise SystemExit("Existing post-commit hook left untouched")
        if helper.exists() and not hook.exists():
            raise SystemExit("Existing helper left untouched")
        if git("remote", "get-url", "--push", "--all", "origin") != URL:
            raise SystemExit("Unexpected push destination")
        helper.write_bytes(Path(__file__).read_bytes())
        hook.write_bytes(HOOK)
        hook.chmod(0o755)
        subprocess.run(["git", "config", "--local", "h747.autopush", "true"], check=True)
        print("Enabled for local main only")
        return
    if args.background:
        enabled = subprocess.run(["git", "config", "--local", "--bool", "h747.autopush"],
                                 text=True, stdout=subprocess.PIPE)
        if enabled.stdout.strip() != "true":
            return
    if git("symbolic-ref", "-q", "HEAD") != REF:
        return
    if git("remote", "get-url", "--push", "--all", "origin") != URL:
        raise SystemExit("Unexpected push destination")
    if git("ls-files", "--unmerged"):
        raise SystemExit("Unmerged paths")
    commit = git("rev-parse", "--verify", REF)
    env = dict(os.environ, GIT_TERMINAL_PROMPT="0", GCM_INTERACTIVE="never")
    cmd = ["git", "-c", "credential.interactive=never", "push", "--no-follow-tags",
           "origin", commit + ":" + REF]
    if args.now:
        raise SystemExit(subprocess.call(cmd, env=env))
    options = ({"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt"
               else {"start_new_session": True})
    with (local / "h747-sync.log").open("ab") as log:
        log.write(f"\n{datetime.now().isoformat()} {commit}\n".encode())
        log.flush()
        subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=log, stderr=log, env=env, **options)


if __name__ == "__main__":
    main()
