# 렌더링 최적화와 지속 프로파일링

## 적용한 최적화

- 도형은 색상·좌표를 정점 데이터에 기록하고 호환되는 연속 명령을 하나의 버퍼에 모은다.
  정점 업로드는 primitive마다 수행하지 않고 batch마다 orphan + upload한다.
- 텍스트는 1024×1024 R8 글리프 아틀라스에 저장하고 페이지별 연속 구간을 배칭한다.
  글리프별 uniform/texture/draw 호출을 없앴다. 줄바꿈·한글·색상·clip을 유지한다.
- 그림자는 64분할 공통 메시와 affine instance 데이터로 출력한다.
  매 객체의 삼각함수 계산·정점 생성·별도 draw를 없앴다.
- 같은 메시의 연속된 월드 객체는 instancing한다. 알파 합성과 앞뒤 관계를 위해
  다른 객체를 건너뛰어 재정렬하지 않는다. 메시가 바뀌면 batch를 제출한다.
- 마을 지형·길·광장·호수 윤곽과 건물 정적 부분을 GPU에 캐시한다.
  물결 셰이더와 굴뚝 연기 등 동적 요소는 계속 갱신한다. R 초기화 시 캐시를 폐기한다.
- 타원은 단위원 표를 재사용한다. VAO와 현재 셰이더 상태를 재사용한다.
- clip 변경, framebuffer 전환, 프레임 종료에서는 pending batch를 반드시 제출한다.
  GPU readback 또는 외부 GL 상태 변경 전에는 `renderer.Flush()`를 호출한다.
- Update 스냅샷은 갱신 콜백이 있는 노드만 보관한다. 기존 공개 위치 필드 호환 때문에
  SceneGraph의 변경 감지 순회 자체는 유지하며 비용을 따로 측정한다.

Draw call 카운터는 실제 `glDrawArrays` 및 `glDrawArraysInstanced` 제출 횟수다.
`logical_draw_requests`는 배칭 전 요청 수이므로 실제 호출 수와 구분한다.

## 기본 로그

실행 작업 폴더의 `performance.jsonl`에 프레임별 구조화 로그를 기록한다.
콘솔에는 초당 한 번 JSON 요약(FPS, p50/p95/p99, draw call)을 출력한다.
파일은 기본 16MiB마다 회전하며 현재 파일 + 이전 3개, 최대 약 64MiB를 보관한다.
버퍼링해서 기록하고 초당 한 번 및 정상 종료 시 flush한다. 비정상 종료 시 마지막
일부 기록이 유실될 수 있다. 경로 접근 실패는 `profiling_error`로 알리고 게임은 계속한다.

모든 레코드에 `schema_version: 1`, `event`, `session_id`가 있다.
시간 단위는 `ms`, 메모리는 `bytes`, 창 크기는 `px`, 횟수는 `calls`다.

| event | 의미 |
| --- | --- |
| `session` | 빌드 종류, GPU·드라이버, 배칭·캐시·후처리·VSync 요청 설정 |
| `frame` | 프레임 ID, 장면, 프레임 간격·FPS, CPU scopes, counters, gauges |
| `gpu_pass` | GPU world/postprocess/ui 구간의 지연 도착한 timestamp 결과 |
| `summary` | 약 1초 구간의 FPS와 프레임 시간 분포 |

`frame_interval_ms`는 이전 render callback 시작부터 현재 시작까지의 시간이다.
첫 프레임에는 `null`이며 이전 프레임의 화면 교체·로그·그 사이 update/대기 비용을 포함한다.
`cpu_render_callback_ms`는 현재 render callback 시작부터 swap 완료까지의 CPU wall time이다.
`logging_ms_previous`는 이전 기록의 포맷·파일 쓰기·요약 출력 비용이다.
CPU scope는 **inclusive/nested**이므로 합산하면 중복 계산된다.

GPU query는 8프레임 ring을 사용하고, `GL_QUERY_RESULT_AVAILABLE`이 확인된 결과만 읽는다.
`glFinish`나 GPU 결과 대기로 계측하지 않는다. 결과는 원래 `frame_id`와 도착한
`available_at_frame_id`로 연결한다. 빠진 샘플은 0ms가 아니라 미측정이다.
GPU 시간은 두 GPU timestamp 사이의 경과 시간이며 GPU 사용률이 아니다.
ring이 아직 사용 중이면 샘플을 건너뛰고 `profiling.gpu_samples_skipped`에 기록한다.

## 측정 영역

| prefix / key | 측정 내용 |
| --- | --- |
| `gameplay.*`, `combat.*`, `inventory.*`, `character.*` | player rules, enemy AI, 공격, 줍기, 포션, 능력 배분 |
| `input.*`, `village.*` | 입력 처리, 마을 이동·상호작용·초기화 |
| `navigation.flow_field`, `collision.*` | 경로장 생성 시간, 충돌 이동·발자국·시야 질의 횟수 |
| `scene.*` | update, bounds 동기화, 컬링·수집, 깊이 정렬, 방문/제외/갱신 노드 수 |
| `render.queue.*` | ground/world/effect/overlay/ui의 CPU 제출 시간 |
| `render.batch_flush`, `render.flush_reason.*` | batch 제출 시간 및 분리 원인 |
| `render.draw_calls`, `render.logical_draw_requests` | 실제 GPU 호출 수, 배칭 전 요청 수 |
| `render.instances`, `render.instance_draw_calls` | instance 수와 instanced draw 수 |
| `render.vertices_submitted`, `render.upload_bytes`, `render.program_changes` | 제출 정점·업로드·프로그램 변경 |
| `text.*` | 레이아웃/큐 구성, 글리프 생성·업로드, cache miss, atlas 페이지 수 |
| `assets.*`, `cache.*`, `terrain.*` | 모델 파일 읽기/쓰기/업로드, 정적 캐시 hit/miss, 지형 생성 |
| `memory.*` | 모델·정적 메시·글리프의 추정 GPU 할당량, CPU batch capacity |
| `window.*`, `render.framebuffer_allocate` | 창 크기와 framebuffer 재할당 시간 |
| `present.swap_buffers`, `present.vsync_interval` | 화면 교체 CPU 대기, 읽을 수 있을 때 실제 swap interval |
| `actor.draw.*`, `actor.shadow.*`, `actor.update.*` | 상세 모드의 Actor 이름별 CPU scope |
| `opengl.error.<number>` | 상세 모드의 OpenGL 오류 카운트 |

리소스 메모리 수치는 엔진이 관리하는 버퍼의 추정 용량이며 프로세스 전체 RAM/VRAM이 아니다.
기본 계측은 CPU/GPU 병목 분류를 위한 것이며 드라이버 내부 대기 원인을 자동 확정하지 않는다.

## 설정 (실행 전 환경 변수)

| 변수 | 기본값 | 기능 |
| --- | --- | --- |
| `SG_PROFILE` | `1` | `0`: 계측/로그 끔, `1`: 일반, `2`: Actor별 상세·GL 오류 확인 |
| `SG_PROFILE_PATH` | `performance.jsonl` | 로그 경로; 부모 폴더는 미리 생성 |
| `SG_PROFILE_FRAME_STRIDE` | `1` | N프레임마다 frame/GPU 기록. 요약 통계는 모든 프레임을 사용 |
| `SG_PROFILE_ROTATE_MB` | `16` | 파일당 한도(1~1024MiB) |
| `SG_PROFILE_KEEP_FILES` | `4` | 현재 파일을 포함한 보관 파일 수(1~16) |
| `SG_LOG_EVERY_FRAME` | `0` | `1`이면 기존 매 프레임 FPS/draw 콘솔 출력 추가. 성능 비교에서는 0 권장 |
| `SG_BATCHING` | `1` | `0`은 비교를 위해 요청마다 제출 |
| `SG_STATIC_CACHE` | `1` | `0`은 정적 geometry를 매 프레임 다시 생성 |
| `SG_POSTPROCESS` | `1` | `0`은 효과 없이 framebuffer를 복사하여 GPU 비용 비교 |
| `SG_VSYNC` | `1` | `0`은 처리량 측정용, `1`은 수직 동기화 요청. 드라이버가 재정의할 수 있음 |
| `SG_SEED` | 임의 | 사냥터 재현용 초기 RNG seed |

상세 모드는 계측 부하가 더 크다. 기본 모드와 `SG_PROFILE=0`도 비교해야 한다.
120FPS의 기준은 8.33ms이며, `over_120fps_budget`는 예산 초과 표시이지 원인 판정이 아니다.

```powershell
$env:SG_PROFILE='1'
$env:SG_PROFILE_PATH='performance.jsonl'
./x64/Release/SimpleGame.exe
python tools/analyze_performance.py performance.jsonl --warmup 60 --out performance-report.json
```

회전 파일도 모두 전달하면 session/frame ID로 결합한다. 잘린 마지막 JSON 줄은
`invalid_json_lines`로 보고한다. GPU 결과는 같은 session/frame ID에만 연결한다.

## 반복 비교

```powershell
python tools/benchmark_performance.py --frames 240 --width 1600 --height 1000
```

Release 실행 파일로 forest/village × reference/optimized를 순차 실행한다.
각 실행은 자동 종료되고 고정 seed·해상도·VSync=0을 사용한다. 처음 60프레임을 제외한다.
reference는 이전 버전 실행 파일이 아니라 **동일 실행 파일의 배칭·정적 캐시 비활성 모드**다.
숨김 창 처리량은 실제 창·주사율·VSync·입력 조건의 플레이 FPS를 보장하지 않는다.

추가 코드의 비용을 측정할 때는 안정적인 `subsystem.operation` 이름을 사용한다:

```cpp
PERF_SCOPE("navigation.path_search");
Performance::Profiler::Get().Count("navigation.nodes_expanded", expanded);
Performance::Profiler::Get().Gauge("navigation.open_set_size", openSet.size());
```

키에 프레임 번호·객체 ID·임의 문자열을 붙이지 않는다. 수치는 값으로 기록하고,
새 GPU 단계는 Renderer의 timestamp ring에 begin/end 쌍을 추가한다.
현재 모든 모듈의 주요 경로를 계측했지만, 미래의 새 코드는 scope를 추가해야 측정된다.
