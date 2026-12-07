# 달빛마을 음악과 효과음

이 프로젝트 전용으로 작성한 선율과 화성을 하프·벨·플루트·현악·저음·타악 합성으로 저장한 PCM WAV입니다. 외부 샘플과 다운로드 음원은 사용하지 않았습니다. 제작 스크립트는 `generate_audio.py`, 배포 음원과 해시 기록은 `../../SimpleGame/Assets/Audio/`에 있습니다. 일반 게임 빌드와 실행에는 Python이 필요하지 않습니다.

| 음악 | 길이 | 용도 |
| --- | --- | --- |
| title.wav | 50.526초 | 시작 화면, 종과 하프 |
| village.wav | 45.714초 | 마을과 촌장님 집, 플루트와 하프 |
| forest.wav | 56.471초 | 숲 탐험, 느린 벨과 현악 |
| boss.wav | 32초 | 가까운 보스와의 전투, 저음과 타악 |
| ending.wav | 53.333초 | 엔딩 이후, 플루트와 현악 |

음악은 16마디 반복이며 잔향까지 반복 경계에 이어지게 합성했습니다. 스테레오 22,050 Hz / 16비트, 효과음은 같은 샘플레이트의 모노입니다. 중첩 재생을 위한 헤드룸을 확보했습니다. `manifest.json`에 길이·파형 피크·SHA-256을 기록합니다.

효과음은 click, open, close, coin, quest, pickup, potion, rune, bell, deny, death, swing, hit, hurt, step의 15종입니다. XAudio2의 고정된 12개 효과음 보이스로 재생하며, 과도한 같은 효과음의 연속 재생을 제한합니다. 음악은 효과음과 독립적으로 1.4초 교차 전환됩니다.

음원을 재제작할 때만 `python -m pip install numpy` 후 저장소 루트에서 `python Art/Audio/generate_audio.py`를 실행합니다. 현재의 20개 WAV와 manifest를 재생성하므로 소리를 바꿀 때만 사용합니다.

구현에 참고한 Windows 문서: [XAudio2 재생](https://learn.microsoft.com/en-us/windows/win32/xaudio2/how-to--play-a-sound-with-xaudio2), [반복 버퍼 제출](https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2sourcevoice-submitsourcebuffer).
