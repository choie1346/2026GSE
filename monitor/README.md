# 로컬 게임 모니터

현재 `MoonlitOpenWorld` 게임이 보내는 주민·몬스터·지역 상태를 로컬 브라우저에서 봅니다. 서버와 게임 사이 통신은 `127.0.0.1`을 사용합니다. 추가 Python 패키지는 필요 없습니다.

```powershell
.\Build.ps1
python monitor/launch_game.py
```

`monitor/StartGameMonitor.cmd`로도 실행할 수 있습니다. 기본 주소는 `http://127.0.0.1:8765`이며 `SG_MONITOR_PORT`로 포트를 변경합니다. 서버 종료는 Ctrl+C, 게임 종료는 게임 창에서 합니다. 게임만 실행하려면 루트의 `Play.cmd`를 사용합니다.

```powershell
python -m unittest discover -s monitor -p test_monitor.py
python monitor/test_game_connection.py --exe x64/Release/MoonlitOpenWorld.exe
```

`demo_sender.py`는 서버 단위 검사의 입력 데이터와 수동 모니터 시연에 사용하는 도구입니다. 실제 게임 연결 검사는 현재 실행 파일로 진행합니다.
