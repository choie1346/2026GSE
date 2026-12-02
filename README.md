# 달빛마을 · Moonlit Open World

OpenGL 3.3 / C++로 만든 마을 탐험 RPG입니다. 현재 사용하는 게임 프로젝트는 이 저장소 하나입니다.

## 실행과 빌드

Windows에서 Visual Studio 2022의 **C++를 사용한 데스크톱 개발** 도구와 Windows SDK가 필요합니다. OpenGL 3.3 지원 그래픽 드라이버를 사용하세요.

```powershell
.\Build.ps1
.\Play.cmd
```

솔루션은 `MoonlitOpenWorld.sln`, 실행 파일은 `x64/Release/MoonlitOpenWorld.exe`입니다. 빌드 시 필요한 DLL과 최종 게임 에셋을 실행 폴더로 복사합니다. 빌드 결과·IDE 캐시·촬영 결과는 Git에 올리지 않습니다. `Play.cmd`는 실행 파일이 없으면 먼저 빌드를 실행합니다.

## 조작과 현재 게임

| 조작 | 동작 |
| --- | --- |
| WASD / Shift | 이동 / 달리기 |
| E | 대화·채집·조사·촌장님 집 출입 |
| Space / 마우스 왼쪽 | 공격 |
| Q | 회복약 사용 |
| C / I / J | 능력치 / 소지품 / 퀘스트 기록 |
| T / Esc | 길 안내 / 창 닫기·종료 |
| R | 사망 후 마을 복귀 / 엔딩 후 새 여정 |

광장 서쪽의 큰 촌장 저택에서 첫 퀘스트를 받습니다. 촌장은 집무실 안에 있고 주민·기사 16명이 마을 길을 돌아다닙니다. NPC는 기존 SD 얼굴과 체형을 유지하며 색과 머리 모양에 차이를 줍니다. 무기는 대장장이, 회복약은 약초꾼에게 구입합니다.

채집·전투·두 퍼즐을 섞은 12개 퀘스트, 슬라임·늑대, 서로 다른 중간 보스 4마리와 최종 보스, 마을 중앙 기억의 분수에서 선택하는 엔딩 4개가 있습니다. 경험치는 처치 즉시 적립됩니다. 프로그램 종료 후 진행을 저장하는 기능은 아직 없습니다. [퀘스트와 결말](SimpleGame/Campaign.md)을 참고하세요.

## 폴더

- `SimpleGame/`: 현재 소스·셰이더·런타임 에셋과 필요한 GLEW/FreeGLUT 라이브러리.
- `Art/`: 현재 사용하는 모델의 Blender 원본·제작 스크립트·입력 이미지. 옛 시안과 중복 내보내기 파일은 제외했습니다.
- `tests/`: 현재 SceneGraph 테스트.
- `monitor/`: 게임에 연결된 로컬 모니터 서버와 화면. [실행 안내](monitor/README.md).
- `docs/`: 현재 스토리에 사용한 초기 기획서.

## 검사

Python 검사에는 `python -m pip install -r requirements-dev.txt`로 Pillow를 설치합니다.

```powershell
python verify_living_assets.py
python verify_atmosphere.py current --scenes village mayor-house mayor-interior npc-lineup forest --frames 100 --selftest
```

현재 에셋과 배포 파일 일치, NPC 얼굴·체형 보존, 촌장 집 출입·가구 충돌·대화 접근, 주민 이동, 길·주택 겹침, 12개 지형 시드, 퀘스트·상점·전투·퍼즐·엔딩과 UI 입력을 검사합니다. 결과는 Git에서 제외한 `verification/`에 생성됩니다. [SceneGraph 구조](SimpleGame/SceneGraph.md).
