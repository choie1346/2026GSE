"""Start the monitor and the actual game with one command."""
import os
from pathlib import Path
import subprocess
import threading
import webbrowser

from server import make_server


def main():
    executable = Path(__file__).resolve().parents[1] / 'x64' / 'Release' / 'MoonlitOpenWorld.exe'
    if not executable.is_file():
        raise SystemExit('먼저 Build.ps1로 게임을 빌드하세요.')
    try:
        port = int(os.environ.get('SG_MONITOR_PORT', '8765'))
        server = make_server(port)
    except (ValueError, OverflowError, OSError) as error:
        raise SystemExit(f'모니터 서버 시작 실패: {error}\n이미 server.py가 실행 중이면 게임 exe를 직접 실행하세요.')
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        environment = dict(os.environ, SG_MONITOR='1', SG_MONITOR_PORT=str(server.server_port), SG_BENCHMARK_FRAMES='0')
        # Interactive launcher: leave the game running when the monitor is closed.
        subprocess.Popen([str(executable)], cwd=executable.parent, env=environment)
        url = f'http://127.0.0.1:{server.server_port}'
        webbrowser.open(url)
        print(f'게임 모니터: {url}\n서버 종료: Ctrl+C (게임은 게임 창에서 종료)', flush=True)
        while thread.is_alive():
            thread.join(0.5)
    except KeyboardInterrupt:
        pass
    finally:
        server.shutdown()
        server.server_close()
        thread.join()


if __name__ == '__main__':
    main()
