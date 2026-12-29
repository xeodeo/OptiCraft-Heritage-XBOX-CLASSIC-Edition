#!/usr/bin/env python3
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SDL_NET_DIR = os.path.join(ROOT, 'external', 'SDL_net')
SDL_NET_URL = 'https://github.com/libsdl-org/SDL_net.git'
SDL_NET_COMMIT = 'b1085eed744eab0c894a5306d822c9241bcf0228'


def run(cmd, cwd=None):
    print('+', ' '.join(cmd))
    subprocess.check_call(cmd, cwd=cwd)


def ensure_sdl_net():
    if os.path.isdir(SDL_NET_DIR) and os.path.exists(os.path.join(SDL_NET_DIR, 'CMakeLists.txt')):
        # Ensure pinned commit is present/checked out when it's a git repo.
        if os.path.isdir(os.path.join(SDL_NET_DIR, '.git')):
            head = subprocess.run(['git', '-C', SDL_NET_DIR, 'rev-parse', 'HEAD'],
                                  capture_output=True, text=True)
            if head.returncode == 0 and head.stdout.strip() == SDL_NET_COMMIT:
                return
            # fetch/checkout pinned commit
            run(['git', '-C', SDL_NET_DIR, 'fetch', '--depth', '1', 'origin', SDL_NET_COMMIT])
            run(['git', '-C', SDL_NET_DIR, 'checkout', SDL_NET_COMMIT])
        return
    if os.path.exists(SDL_NET_DIR) and not os.path.isdir(SDL_NET_DIR):
        raise SystemExit('external/SDL_net exists but is not a directory')
    os.makedirs(os.path.dirname(SDL_NET_DIR), exist_ok=True)
    run(['git', 'clone', '--no-checkout', SDL_NET_URL, SDL_NET_DIR])
    run(['git', '-C', SDL_NET_DIR, 'fetch', '--depth', '1', 'origin', SDL_NET_COMMIT])
    run(['git', '-C', SDL_NET_DIR, 'checkout', SDL_NET_COMMIT])


def main():
    ensure_sdl_net()
    print('deps ok')


if __name__ == '__main__':
    main()
