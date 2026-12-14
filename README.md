# 달빛마을 · Moonlit Open World

OpenGL 3.3 / C++로 만든 마을 탐험 RPG입니다. 게임 소스와 실행에 필요한 최종 에셋, 로컬 모니터링 파일을 포함합니다.

## 실행과 빌드

Windows에서 Visual Studio 2022의 **C++를 사용한 데스크톱 개발** 도구와 Windows SDK, OpenGL 3.3 지원 그래픽 드라이버가 필요합니다. 게임 빌드와 실행에는 Python이나 Blender가 필요 없습니다.

```powershell
.\Build.ps1
.\Play.cmd
```

솔루션은 `MoonlitOpenWorld.sln`, 실행 파일은 `x64/Release/MoonlitOpenWorld.exe`입니다. `Play.cmd`는 실행 파일이 없으면 먼저 빌드합니다. 빌드할 때 DLL과 `SimpleGame/Assets/`의 모델·UI 이미지·음원을 실행 폴더로 복사합니다.

시작 화면에서 **게임 시작** 버튼 또는 Enter를 누르면 시작합니다. 광장 서쪽의 큰 촌장 저택에서 첫 퀘스트를 받습니다. 전투·채집·퍼즐을 섞은 퀘스트 20개와 엔딩 4개가 있습니다. 종료 후 진행을 저장하는 기능은 없습니다.

## 조작

| 조작 | 동작 |
| --- | --- |
| WASD / Shift | 이동 / 달리기 |
| E | 대화·채집·조사·촌장님 집 출입 |
| Space / 마우스 왼쪽 | 공격 |
| Q | 회복약 사용 |
| C / I / J | 능력치 / 소지품 / 퀘스트 기록 |
| K | 발견한 기억 읽기 |
| T / Esc | 길 안내 / 창 닫기·종료 |
| O / M | 소리 설정 / 전체 음소거 |
| R | 사망 후 마을 복귀 / 엔딩 후 새 여정 |

무기는 대장장이, 회복약은 약초꾼에게 구입합니다. 경험치는 적 처치 즉시 적립되며, 기억 조각은 E로 줍습니다.

## 로컬 모니터링

`monitor/StartGameMonitor.cmd`를 실행하면 게임과 모니터를 함께 엽니다. 이 기능에는 Python이 필요하며 추가 패키지는 필요 없습니다. 플레이어·FPS·퀘스트·기억·엔딩·보스·NPC 상태를 표시합니다. [실행 안내](monitor/README.md).

## 파일 구성

- `SimpleGame/`: C++ 소스, 셰이더, 빌드 프로젝트와 필요한 외부 라이브러리.
- `SimpleGame/Assets/`: 게임에 사용하는 최종 모델·UI PNG·음원.
- `monitor/`: 로컬 모니터 서버, 실행기와 웹 화면.
- `Build.ps1`, `Play.cmd`, `MoonlitOpenWorld.sln`: 빌드와 게임 실행.

모델·음원 제작 도구, Blender 원본, 기획 문서, 별도 테스트 파일은 포함하지 않습니다. 외부 라이브러리의 라이선스는 `SimpleGame/Dependencies/LICENSE.*.txt`에 있습니다. 생성되는 빌드 결과와 로그는 Git에서 제외합니다.
