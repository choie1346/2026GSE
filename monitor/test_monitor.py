import copy
import json
import threading
import unittest
import urllib.error
import urllib.request

from demo_sender import sample
from server import Store, make_server


class MonitorTests(unittest.TestCase):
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
            for path in ('/', '/app.js'):
                with urllib.request.urlopen(base + path) as response:
                    self.assertEqual(response.status, 200)
            request = urllib.request.Request(base + '/api/messages', data=json.dumps(sample(1, 1)).encode(), headers={'Content-Type':'application/json'})
            with urllib.request.urlopen(request) as response:
                self.assertEqual(response.status, 202)
            with urllib.request.urlopen(base + '/api/state') as response:
                state = json.load(response)
                self.assertEqual(state['worlds'][0]['worldId'], 'demo-1')
                self.assertGreater(state['worlds'][0]['receivedAt'], 0)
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
