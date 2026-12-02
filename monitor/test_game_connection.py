"""Opt-in smoke test using the real OpenGL game, not a demo publisher.

Run from the repository: python monitor/test_game_connection.py --exe x64/Release/MoonlitOpenWorld.exe
The game's existing benchmark mode hides its window and exits automatically.
"""
import argparse
import os
from pathlib import Path
import subprocess
import threading
import time

from server import make_server


def run(executable):
    server = make_server(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        for scene in ('forest', 'village'):
            environment = dict(os.environ, SG_MONITOR='1', SG_MONITOR_PORT=str(server.server_port),
                               SG_WORLD_ID='connection-test-' + scene, SG_PROFILE='0',
                               SG_BENCHMARK_FRAMES='800', SG_BENCHMARK_SCENE=scene,
                               SG_BENCHMARK_WIDTH='320', SG_BENCHMARK_HEIGHT='240')
            with subprocess.Popen([str(executable)], cwd=executable.parent, env=environment,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                  creationflags=subprocess.CREATE_NO_WINDOW) as process:
                try:
                    _, errors = process.communicate(timeout=60)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.communicate()
                    raise AssertionError('Game did not finish its benchmark')
                assert process.returncode == 0, errors.decode(errors='replace')
            worlds = server.store.snapshot()['worlds']
            world = next((w for w in worlds if w['worldId'] == 'connection-test-' + scene), None)
            assert world is not None, 'No actual game snapshot: ' + errors.decode(errors='replace')
            village, forest = world['villages']
            assert len(village['npcs']) == 19, village
            assert village['npcs'][0]['name'] == '마라 촌장', village['npcs'][0]
            assert village['npcs'][0]['hp'] is None
            assert village['npcs'][0]['x'] < 0, 'Mayor must be in the village interior'
            assert village['monsterCount'] == 0
            assert forest['monsterCount'] > 0, forest
            assert forest['active'] == (scene == 'forest')
            assert village['active'] == (scene == 'village')
            assert world['receivedAt'] <= time.time()
            print(f'PASS real game / {scene}: 19 NPCs, indoor mayor, living monsters, UTF-8 names, active region')
    finally:
        server.shutdown()
        server.server_close()
        thread.join()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path, required=True)
    run(parser.parse_args().exe.resolve())
