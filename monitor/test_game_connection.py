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
import json

from server import make_server


def run(executable, scenes, output=None):
    server = make_server(0)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        captured = []
        for scene in scenes:
            environment = dict(os.environ, SG_MONITOR='1', SG_MONITOR_PORT=str(server.server_port),
                               SG_WORLD_ID='connection-test-' + scene, SG_PROFILE='0',
                               SG_BENCHMARK_FRAMES='1200', SG_BENCHMARK_SCENE=scene, SG_VSYNC='0', SG_AUDIO='0', SG_SEED='12345',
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
            assert forest['active'] == (scene in ('forest', 'guardian-enraged'))
            assert village['active'] == (scene not in ('forest', 'guardian-enraged', 'start-screen'))
            assert world['receivedAt'] <= time.time()
            game = world['game']
            assert len(game['combat']['bosses']) == 5
            assert len(game['combat']['species']) == 7
            assert sum(s['alive'] for s in game['combat']['species']) == forest['monsterCount']
            assert game['campaign']['totalQuests'] == 20
            assert game['player']['location']
            assert game['performance']['frames'] >= 0
            if scene == 'village':
                assert game['mode'] == 'playing' and not game['paused']
                assert any(n['state'] == 'moving' for n in village['npcs']), 'Roaming NPCs must be reported as moving'
            if scene == 'start-screen':
                assert game['mode'] == 'title' and game['paused']
                assert not any(n['state'] == 'moving' for n in village['npcs'])
            if scene == 'mayor-dialogue':
                assert village['npcs'][0]['talks'] >= 1
                assert game['player']['location'] == '촌장님의 집'
                assert game['records']['discovered'] >= 1
            if scene == 'memory-name':
                assert game['mode'] == 'paused' and game['panel'] == 'memory'
                assert game['records']['reading'] == '돌에 맡긴 이름'
                assert game['records']['page'] == 1 and game['records']['pages'] == 2
            if scene == 'guardian-enraged':
                boss = next(b for b in game['combat']['bosses'] if b['id'] == 'boss-6')
                assert boss['hp'] == 300 and boss['maxHp'] == 1200 and boss['stage'] == 3 and boss['active']
            if scene.startswith('after-'):
                assert game['mode'] == 'ending' and game['ending']['support'] == 5
                assert len(game['ending']['pledges']) == 5
                assert game['ending']['world']['dryFountain'] == (scene == 'after-stop')
            captured.append(world)
            if output:
                output.parent.mkdir(parents=True, exist_ok=True)
                output.write_text(json.dumps({'worlds':captured},ensure_ascii=False,indent=2),encoding='utf-8')
            print(f'PASS real game / {scene}: NPC movement/talks, player, quest, records, five bosses, ending and performance snapshot', flush=True)
    finally:
        server.shutdown()
        server.server_close()
        thread.join()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--scenes', nargs='+', default=['village','forest','start-screen','mayor-dialogue','memory-name','guardian-enraged','after-stop','after-share'])
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    run(args.exe.resolve(),args.scenes,args.output)
