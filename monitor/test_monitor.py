import copy
import json
import threading
import unittest
import urllib.error
import urllib.request

from server import Store, make_server


def sample(world=1, sequence=1):
    """Deterministic test input; never published by the actual game launcher."""
    return {'schemaVersion': 1, 'type': 'world.snapshot', 'worldId': f'test-{world}',
            'name': f'[테스트] 월드 {world}', 'sequence': sequence,
            'villages': [{'id': 'village-1', 'name': '달빛 마을' if world == 1 else '숲의 마을',
                          'status': 'normal' if world == 1 else 'warning', 'monsterCount': 8 + world,
                          'npcs': [{'id': f'test-npc-{world}-{n}', 'name': name,
                                    'state': ('idle', 'working', 'combat')[n],
                                    'hp': 100 if n < 2 else 50, 'maxHp': 100}
                                   for n, name in enumerate(('경비병', '상인', '정찰병'))]}]}


def rich_sample(sequence=1):
    message = sample(1, sequence)
    message['game'] = {
        'mode': 'paused', 'panel': 'memory', 'paused': True,
        'player': dict(hp=75, maxHp=100, level=1, xp=12, nextLevelXp=40, gold=58,
                       potions=2, shards=3, weapon=1, x=-46.2, y=16.4, location='달빛마을', moving=False, running=False),
        'campaign': dict(phase=3, quest=2, totalQuests=20, chapter='제1막 · 아름다운 마을', title='빈 의자의 이름',
                         objective='니아와 대화하기', tasks=[dict(text='니아와 대화', value=0, total=1)]),
        'records': dict(discovered=2, unread=1, latest='작은 종과 큰 종', reading='작은 종과 큰 종', page=2, pages=3),
        'ending': dict(choice=-1, title='', support=1, required=3,
                       pledges=[dict(name='마라 촌장', memory='어머니의 얼굴')],
                       world=dict(dryFountain=False, dormantFlowers=False, bellSilent=False, freedSpirits=False)),
        'combat': dict(kills=4, species=[dict(name='숲 슬라임', alive=9)],
                       bosses=[dict(id='boss-6', name='망각의 수호자', state='sealed', pattern='', hp=1200,
                                    maxHp=1200, stage=1, active=False, x=62.5, y=65.5)]),
        'performance': dict(fps=61.5, frames=1234, drawCalls=129),
        'audio': dict(music=.38, effects=.7, muted=False, available=True),
    }
    return message


class MonitorTests(unittest.TestCase):
    def test_rich_state_and_legacy_publishers(self):
        store = Store()
        message = rich_sample()
        store.accept(message)
        state = store.snapshot()['worlds'][0]['game']
        self.assertEqual(state['records']['page'], 2)
        self.assertEqual(state['ending']['pledges'][0]['memory'], '어머니의 얼굴')
        self.assertEqual(state['combat']['bosses'][0]['hp'], 1200)
        legacy = sample(2, 1)
        store.accept(legacy)
        self.assertNotIn('game', store.snapshot()['worlds'][1])

    def test_invalid_game_data_preserves_last_snapshot(self):
        store = Store()
        store.accept(rich_sample())
        mutations = [
            lambda g: g.update(mode='unknown'),
            lambda g: g.update(paused=1),
            lambda g: g['player'].update(hp=True),
            lambda g: g['player'].update(hp=101),
            lambda g: g['player'].update(x=float('inf')),
            lambda g: g['campaign'].update(quest=21),
            lambda g: g['records'].update(unread=3),
            lambda g: g['records'].update(page=4),
            lambda g: g['ending'].update(support=2),
            lambda g: g['ending']['world'].update(dryFountain='yes'),
            lambda g: g['combat']['bosses'][0].update(hp=-1),
            lambda g: g['combat']['bosses'].append(copy.deepcopy(g['combat']['bosses'][0])),
            lambda g: g['performance'].update(fps=float('nan')),
            lambda g: g['audio'].update(music=1.5),
        ]
        for mutate in mutations:
            with self.subTest(mutation=mutate):
                message = rich_sample(2)
                mutate(message['game'])
                with self.assertRaises(ValueError):
                    store.accept(message)
                self.assertEqual(store.snapshot()['worlds'][0]['sequence'], 1)

    def test_real_game_npc_without_health_and_talking(self):
        store = Store()
        message = sample(1, 1)
        npc = message['villages'][0]['npcs'][0]
        npc.update(hp=None, maxHp=None, state='talking', x=17.0, y=16.0, talks=1)
        message['villages'][0]['active'] = True
        store.accept(message)
        self.assertIsNone(store.snapshot()['worlds'][0]['villages'][0]['npcs'][0]['hp'])
        invalid = copy.deepcopy(message)
        invalid['sequence'] = 2
        invalid['villages'][0]['npcs'][0]['maxHp'] = 100
        with self.assertRaises(ValueError):
            store.accept(invalid)

    def test_world_isolation_replacement_and_sequence(self):
        store = Store()
        store.accept(sample(1, 1))
        store.accept(sample(2, 1))
        update = sample(1, 2)
        update['villages'] = []
        store.accept(update)
        worlds = store.snapshot()['worlds']
        self.assertEqual(len(worlds), 2)
        self.assertEqual(worlds[0]['villages'], [])
        self.assertEqual(len(worlds[1]['villages'][0]['npcs']), 3)
        with self.assertRaises(ValueError):
            store.accept(sample(1, 1))

    def test_bad_messages_do_not_replace_good_state(self):
        store = Store()
        store.accept(sample(1, 1))
        mutations = [
            lambda m: m.update(schemaVersion=2),
            lambda m: m['villages'][0].update(monsterCount=-1),
            lambda m: m['villages'][0].update(monsterCount=True),
            lambda m: m['villages'][0]['npcs'][0].update(hp=float('nan')),
            lambda m: m['villages'][0]['npcs'][0].update(hp=101),
            lambda m: m['villages'][0]['npcs'][0].update(state='unknown'),
            lambda m: m['villages'][0]['npcs'].append(copy.deepcopy(m['villages'][0]['npcs'][0])),
        ]
        for mutate in mutations:
            message = sample(1, 2)
            mutate(message)
            with self.assertRaises(ValueError):
                store.accept(message)
            self.assertEqual(store.snapshot()['worlds'][0]['sequence'], 1)

    def test_http_roundtrip_and_invalid_json(self):
        server = make_server(0)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        base = f'http://127.0.0.1:{server.server_port}'
        try:
            for path in ('/', '/app.js', '/brand-logo.png'):
                with urllib.request.urlopen(base + path) as response:
                    self.assertEqual(response.status, 200)
            request = urllib.request.Request(base + '/api/messages', data=json.dumps(sample(1, 1)).encode(), headers={'Content-Type':'application/json'})
            with urllib.request.urlopen(request) as response:
                self.assertEqual(response.status, 202)
            with urllib.request.urlopen(base + '/api/state') as response:
                state = json.load(response)
                self.assertEqual(state['worlds'][0]['worldId'], 'test-1')
                self.assertGreater(state['worlds'][0]['receivedAt'], 0)
            message = rich_sample(2)
            request = urllib.request.Request(base + '/api/messages', data=json.dumps(message, ensure_ascii=False).encode('utf-8'), headers={'Content-Type':'application/json'})
            with urllib.request.urlopen(request) as response:
                self.assertEqual(response.status, 202)
            with urllib.request.urlopen(base + '/api/state') as response:
                self.assertEqual(json.load(response)['worlds'][0]['game']['records']['reading'], '작은 종과 큰 종')
            for body in (b'{bad', b'null', b'[]'):
                request = urllib.request.Request(base + '/api/messages', data=body, headers={'Content-Type':'application/json'})
                with self.assertRaises(urllib.error.HTTPError) as caught:
                    urllib.request.urlopen(request)
                self.assertEqual(caught.exception.code, 400)
        finally:
            server.shutdown()
            server.server_close()
            thread.join()


if __name__ == '__main__':
    unittest.main()
