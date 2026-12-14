"""Local JSON snapshot receiver; Python standard library only."""
import argparse
import json
import math
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent
LIMIT = 2 * 1024 * 1024


def validate_game(game):
    """Optional rich telemetry; schema-1 NPC-only publishers remain supported."""
    def require(ok, detail):
        if not ok:
            raise ValueError('game: ' + detail)

    def obj(parent, key):
        value = parent.get(key)
        require(isinstance(value, dict), key + ' must be an object')
        return value

    def integer(parent, key, minimum=0, maximum=None):
        value = parent.get(key)
        require(type(value) is int and value >= minimum and (maximum is None or value <= maximum), key + ' is out of range')
        return value

    def number(parent, key, minimum=None, maximum=None):
        value = parent.get(key)
        require(type(value) in (int, float) and math.isfinite(value) and (minimum is None or value >= minimum) and (maximum is None or value <= maximum), key + ' must be finite and in range')
        return value

    def text(parent, key, empty=False):
        value = parent.get(key)
        require(isinstance(value, str) and len(value) <= 3000 and (empty or value.strip()), key + ' must be text')
        return value

    def boolean(parent, key):
        require(type(parent.get(key)) is bool, key + ' must be boolean')

    def rows(parent, key, maximum):
        value = parent.get(key)
        require(isinstance(value, list) and len(value) <= maximum and all(isinstance(row, dict) for row in value), key + ' must be an array of objects')
        return value

    require(isinstance(game, dict), 'must be an object')
    require(game.get('mode') in ('title', 'playing', 'paused', 'dead', 'ending'), 'invalid mode')
    require(game.get('panel') in ('none', 'stats', 'inventory', 'sound-settings', 'blacksmith', 'herbalist', 'lake-puzzle', 'temple-puzzle', 'ending-choice', 'ending', 'journal', 'memory'), 'invalid panel')
    boolean(game, 'paused')
    player = obj(game, 'player')
    maximum = integer(player, 'maxHp', 1)
    integer(player, 'hp', 0, maximum)
    integer(player, 'level', 1)
    for key in ('xp', 'gold', 'potions', 'shards'):
        integer(player, key)
    integer(player, 'nextLevelXp', 1)
    integer(player, 'weapon', 0, 2)
    for key in ('x', 'y'):
        number(player, key)
    for key in ('moving', 'running'):
        boolean(player, key)
    text(player, 'location')
    campaign = obj(game, 'campaign')
    integer(campaign, 'phase', 0, 1000)
    count = integer(campaign, 'totalQuests', 1, 1000)
    integer(campaign, 'quest', 1, count)
    for key in ('chapter', 'title', 'objective'):
        text(campaign, key)
    for task in rows(campaign, 'tasks', 30):
        text(task, 'text')
        integer(task, 'value')
        integer(task, 'total', 1)
    records = obj(game, 'records')
    discovered = integer(records, 'discovered', 0, 1000)
    integer(records, 'unread', 0, discovered)
    text(records, 'latest', empty=True)
    reading = text(records, 'reading', empty=True)
    pages = integer(records, 'pages', 0, 1000)
    page = integer(records, 'page', 0, pages)
    require((bool(reading) and 1 <= page <= pages) or (not reading and page == pages == 0), 'inconsistent reading page')
    ending = obj(game, 'ending')
    integer(ending, 'choice', -1, 3)
    text(ending, 'title', empty=True)
    support = integer(ending, 'support', 0, 5)
    integer(ending, 'required', 1, 5)
    pledges = rows(ending, 'pledges', 5)
    require(len(pledges) == support, 'pledge count must match support')
    for pledge in pledges:
        text(pledge, 'name')
        text(pledge, 'memory')
    require(len({p['name'] for p in pledges}) == support, 'duplicate pledge')
    world = obj(ending, 'world')
    for key in ('dryFountain', 'dormantFlowers', 'bellSilent', 'freedSpirits'):
        boolean(world, key)
    combat = obj(game, 'combat')
    integer(combat, 'kills')
    for species in rows(combat, 'species', 32):
        text(species, 'name')
        integer(species, 'alive')
    bosses = rows(combat, 'bosses', 32)
    for boss in bosses:
        text(boss, 'id')
        text(boss, 'name')
        text(boss, 'pattern', empty=True)
        require(boss.get('state') in ('sealed', 'idle', 'combat', 'casting', 'defeated'), 'invalid boss state')
        maximum = integer(boss, 'maxHp', 1)
        integer(boss, 'hp', 0, maximum)
        integer(boss, 'stage', 1, 3)
        boolean(boss, 'active')
        number(boss, 'x'); number(boss, 'y')
    require(len({b['id'] for b in bosses}) == len(bosses), 'duplicate boss id')
    perf = obj(game, 'performance')
    number(perf, 'fps', 0)
    integer(perf, 'frames'); integer(perf, 'drawCalls')
    audio = obj(game, 'audio')
    number(audio, 'music', 0, 1); number(audio, 'effects', 0, 1)
    boolean(audio, 'muted'); boolean(audio, 'available')


def validate(message):
    def require(condition, detail):
        if not condition:
            raise ValueError(detail)

    def label(value):
        return isinstance(value, str) and 0 < len(value.strip()) <= 200

    require(isinstance(message, dict), 'message must be an object')
    require(type(message.get('schemaVersion')) is int and message['schemaVersion'] == 1, 'schemaVersion must be 1')
    require(message.get('type') == 'world.snapshot', 'type must be world.snapshot')
    require(label(message.get('worldId')), 'worldId is required')
    require(label(message.get('name')), 'world name is required')
    require(type(message.get('sequence')) is int and message['sequence'] >= 0, 'sequence must be a nonnegative integer')
    villages = message.get('villages')
    require(isinstance(villages, list), 'villages must be an array')
    village_ids, npc_ids = set(), set()
    for village in villages:
        require(isinstance(village, dict), 'village must be an object')
        vid = village.get('id')
        require(label(vid), 'village id is required')
        require(vid not in village_ids, 'duplicate village id')
        village_ids.add(vid)
        require(label(village.get('name')), 'village name is required')
        require(village.get('status') in ('normal', 'warning', 'danger', 'offline'), 'invalid village status')
        require('active' not in village or type(village['active']) is bool, 'active must be boolean')
        require(type(village.get('monsterCount')) is int and village['monsterCount'] >= 0, 'monsterCount must be a nonnegative integer')
        require(isinstance(village.get('npcs'), list), 'npcs must be an array')
        for npc in village['npcs']:
            require(isinstance(npc, dict), 'npc must be an object')
            nid = npc.get('id')
            require(label(nid), 'npc id is required')
            require(nid not in npc_ids, 'duplicate npc id within world')
            npc_ids.add(nid)
            require(label(npc.get('name')), 'npc name is required')
            require(npc.get('state') in ('idle', 'moving', 'working', 'talking', 'combat', 'dead', 'offline'), 'invalid npc state')
            for field in ('x', 'y'):
                if field in npc:
                    require(type(npc[field]) in (int, float) and math.isfinite(npc[field]), field + ' must be finite')
            require('talks' not in npc or (type(npc['talks']) is int and npc['talks'] >= 0), 'talks must be nonnegative integer')
            require('hp' in npc and 'maxHp' in npc, 'hp and maxHp are required (nullable)')
            if npc['hp'] is None and npc['maxHp'] is None:
                continue
            for field in ('hp', 'maxHp'):
                value = npc.get(field)
                require(type(value) in (int, float) and math.isfinite(value) and value >= 0, field + ' must be finite and nonnegative')
            require(npc['maxHp'] > 0 and npc['hp'] <= npc['maxHp'], 'invalid hp range')
    if 'game' in message:
        validate_game(message['game'])
    return message


class Store:
    def __init__(self):
        self.lock = threading.Lock()
        self.worlds = {}

    def accept(self, message):
        validate(message)
        with self.lock:
            previous = self.worlds.get(message['worldId'])
            if previous and message['sequence'] <= previous['sequence']:
                raise ValueError('sequence must increase; stale or duplicate snapshot')
            if not previous and len(self.worlds) >= 100:
                raise ValueError('world limit reached (100)')
            self.worlds[message['worldId']] = {**message, 'receivedAt': time.time()}

    def snapshot(self):
        with self.lock:
            return {'serverTime': time.time(), 'staleAfterSeconds': 10, 'worlds': list(self.worlds.values())}


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(5)

    def respond(self, code, payload, content_type='application/json; charset=utf-8'):
        body = payload if isinstance(payload, bytes) else json.dumps(payload, ensure_ascii=False).encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', content_type)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == '/api/state':
            self.respond(200, self.server.store.snapshot())
        elif self.path == '/brand-logo.png':
            self.respond(200, (ROOT.parent / 'SimpleGame/Assets/UI/moonlit-village-logo-v1.png').read_bytes(), 'image/png')
        elif self.path in ('/', '/index.html', '/app.js'):
            filename = 'app.js' if self.path == '/app.js' else 'index.html'
            mime = 'text/javascript' if filename.endswith('.js') else 'text/html'
            self.respond(200, (ROOT / 'dist' / filename).read_bytes(), mime + '; charset=utf-8')
        else:
            self.respond(404, {'error': 'not found'})

    def do_POST(self):
        if self.path != '/api/messages':
            self.respond(404, {'error': 'not found'})
            return
        if self.headers.get('Content-Type', '').split(';')[0].strip() != 'application/json':
            self.respond(415, {'error': 'Content-Type must be application/json'})
            return
        try:
            length = int(self.headers.get('Content-Length', '0'))
            if not 0 < length <= LIMIT:
                self.respond(413, {'error': 'body must be between 1 byte and 2 MiB'})
                return
            message = json.loads(self.rfile.read(length))
            self.server.store.accept(message)
        except (ValueError, UnicodeError, RecursionError, OverflowError) as error:
            self.respond(400, {'error': str(error)})
            return
        self.respond(202, {'accepted': True, 'worldId': message['worldId'], 'sequence': message['sequence']})

    def log_message(self, format, *args):
        if args and str(args[1]) not in ('200', '202'):
            super().log_message(format, *args)


def make_server(port=8765):
    server = ThreadingHTTPServer(('127.0.0.1', port), Handler)
    server.store = Store()
    return server


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    with make_server(args.port) as server:
        print(f'Local monitor: http://127.0.0.1:{server.server_port}', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
