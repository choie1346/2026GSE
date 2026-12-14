# 현재 게임 제작 원본

게임 실행과 C++ 빌드에는 `SimpleGame/Assets`의 최종 파일을 사용합니다. 이 폴더는 현재 모델을 수정하기 위한 원본이며, 옛 캐릭터 시안·중복 GLB/PNG·로그는 정리했습니다.

| 폴더 | 현재 사용하는 원본 |
| --- | --- |
| `Characters-SD` | 플레이어·촌장·약초꾼·기사·주민의 기존 SD 원본과 색상 변형 스크립트. 입력 이미지는 `references/`. |
| `LivingWorld/Original-NPC-Styles` | 현재 NPC 19명의 얼굴·체형을 보존한 Blender 원본과 변형 명세. |
| `LivingWorld` | 몬스터 7종과 기억의 분수 원본·제작 스크립트. |
| `CeramicVillage` | 현재 일반 주택 6종과 자연물. |
| `VillageHouse` | 주택·구조물 제작에서 함께 사용하는 메시 내보내기 함수. |
| `VillageDetails` | 우물·유적·시장·상점 등 현재 마을 구조물. |
| `MayorHouse` | 현재 촌장 저택과 실내 가구 8종. |
| `StoryRelics` | ‘엘·안·리’ 이름의 돌과 새 마을 종의 실제 메시·Blender 원본. |
| `NatureMaterials` | 현재 지형 재질의 입력 아틀라스와 변환 스크립트. |

Blender 파일은 필요한 텍스처를 내장합니다. 제작 도구는 저장소에 복사하지 않고 별도 Python 가상환경에 설치합니다. 일반 게임 빌드에는 이 설치가 필요 없습니다.

```powershell
python -m venv .venv-art
.\.venv-art\Scripts\python -m pip install bpy==5.2.3 numpy==2.5.4 Pillow==11.3.0
.\.venv-art\Scripts\python Art/MayorHouse/build_mayor_house.py
.\.venv-art\Scripts\python Art/LivingWorld/build_npc_styles.py
.\Build.ps1
```

다시 생성되는 GLB·개별 텍스처·미리보기·통계·로그는 Git에서 제외합니다. `.blend`와 입력 이미지, 스크립트·명세가 편집 원본입니다.
