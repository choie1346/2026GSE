"""Send clearly labeled sample worlds. Stop with Ctrl+C to test stale detection."""
import argparse
import json
import time
import urllib.request


def sample(world=1, sequence=None):
    sequence = time.time_ns() if sequence is None else sequence
    return {'schemaVersion': 1, 'type': 'world.snapshot', 'worldId': f'demo-{world}',
            'name': f'[데모] 월드 {world}', 'sequence': sequence,
            'villages': [{'id': 'village-1', 'name': '달빛 마을' if world == 1 else '숲의 마을',
                          'status': 'normal' if world == 1 else 'warning', 'monsterCount': 8 + world,
                          'npcs': [{'id': f'demo-npc-{world}-{n}', 'name': name,
                                    'state': ('idle', 'working', 'combat')[n],
                                    'hp': 100 if n < 2 else 30 + int(time.time()) % 70, 'maxHp': 100}
                                   for n, name in enumerate(('경비병', '상인', '정찰병'))]}]}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    print('데모 송신 중. 종료: Ctrl+C', flush=True)
    try:
        while True:
            for world in (1, 2):
                request = urllib.request.Request(f'http://127.0.0.1:{args.port}/api/messages',
                    data=json.dumps(sample(world)).encode('utf-8'), headers={'Content-Type': 'application/json'})
                with urllib.request.urlopen(request, timeout=3) as response:
                    response.read()
            time.sleep(2)
    except KeyboardInterrupt:
        pass
    except OSError as error:
        raise SystemExit(f'송신 실패: 서버를 먼저 실행하세요. {error}')
