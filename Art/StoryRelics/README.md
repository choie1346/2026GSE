# 이름의 돌과 마을 종

편집 원본은 `Story-Relics.blend`, 제작 스크립트는 `build_relics.py`입니다. 일반 게임 빌드에는 Blender나 Python 모델링 도구가 필요하지 않습니다.

- `name-stone-el/an/ri.mch`: 청록색 석비·팔각 받침·금속 테두리·달빛 보석·이끼와 ‘엘/안/리’의 실제 3D 글자입니다. 글자는 Windows의 맑은 고딕 Bold를 메시로 변환했으며 런타임에서 폰트나 글자 이미지를 읽지 않습니다.
- `village-bell.mch`: 속이 빈 청동 주물 종, 안쪽 벽, 추, 고리, 밧줄, 목재 기둥, 청록색 지붕과 돌 받침입니다. 단면을 회전시켜 종 몸체를 만들었습니다.

최종 파일은 `../../SimpleGame/Assets/Environment/`에 저장합니다. 받침의 낮은 면을 Ground 레이어에, 몸체를 World 레이어에 나누어 그립니다. 이름의 돌은 마을에 계속 남고 조사한 돌에 빛이 켜집니다. ‘엘 → 리 → 안’ 순서와 저녁 종 퀘스트의 진행 방식은 동일합니다.

재제작하려면 저장소 루트에서 아래 명령을 실행합니다.

```powershell
.\.venv-art\Scripts\python Art/StoryRelics/build_relics.py
.\Build.ps1
python verify_relic_assets.py
```

기하 정보와 메시 구성은 `assets.json`에 기록합니다. 내보내기용 GLB·통계 파일은 다시 만들 수 있어 Git에서 제외합니다.
