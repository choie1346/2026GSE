# Actor / SceneGraph 렌더링 구조

SceneGraph는 계층 관리에 더해 **clip 상속, bounds 기반 서브트리 컬링,
transform·bounds 캐시, 프레임별 렌더 큐 구성**을 담당한다.
Actor는 게임 상태와 동작, 배치 위치, 그리기 콜백을 보유한다.

## 렌더링 흐름

1. `Update(dt)`로 게임 로직을 실행한다. 화면 밖 객체도 게임 로직은 갱신한다.
2. `PrepareRender(context)`를 프레임당 한 번 호출한다.
   - 위치·부모·bounds·자식 구성의 변경을 확인한다.
   - 변경된 world position과 해당 조상의 subtree bounds만 다시 계산한다.
   - 부모 clip과 현재 clip 및 viewport의 교집합을 구한다.
   - 교집합이 비거나 subtree bounds가 영역 밖이면 하위 렌더 순회를 생략한다.
   - 보이는 Actor만 레이어별 렌더 큐에 넣고 World 큐만 깊이 정렬한다.
3. Ground → World(그림자, 모델) → Effect를 그린다.
4. 후처리 후 같은 큐의 Overlay → UI를 그린다.

레이어마다 전체 Actor를 복사하거나 재정렬하지 않는다. 사냥터의 나무·바위는
8×8 타일 구역 25개에 나누어 배치해 구역 전체를 한 번에 컬링할 수 있다.
지형은 기존의 재질별 GPU 배치 3개를 유지한다. 알파 혼합 순서를 깨뜨릴 수 있는
임의의 재질 정렬은 하지 않는다.

## 위치와 bounds

현재 transform은 부모 위치를 누적하는 **이동 변환**이다. 회전·스케일은 지원하지 않는다.

- 기본 공간은 World: `p`는 맵 좌표이고, 화면에 `(42*(x-y), -21*(x+y))`로 투영된다.
- `ActorSpace::Screen` 노드는 화면 중심 원점의 픽셀 좌표를 사용하며 카메라의 영향을 받지 않는다.
- `ActorSpace::Inherit`는 부모의 공간을 사용한다. Screen/UI 트리는 World 트리와 분리해 둔다.
- `SetBounds({left,bottom,right,top})`는 **투영된 원점 기준 픽셀 범위**이다.
  애니메이션·그림자를 포함하는 보수적인 범위를 지정한다.
- 부모의 subtree bounds는 본인 및 모든 자식의 범위를 합친다.
  부모 자체의 작은 bounds 때문에 넘쳐 나오는 자식을 컬링하지 않는다.
- bounds를 지정하지 않은 drawable은 보수적으로 무한 영역으로 취급한다.
  따라서 잘못 사라지지는 않지만, 해당 가지의 컬링 효율이 떨어진다.
- 카메라 이동·창 크기 변경은 렌더 큐에 반영되고, world bounds 자체는 재계산하지 않는다.

기존 게임 코드의 `actor.p` 직접 변경을 지원하기 위해 프레임 준비 시 전체 노드의
변경 여부는 확인한다(O(N)). 캐시는 변환·bounds 재계산을 줄이고,
서브트리 컬링은 그 이후의 렌더 순회·큐 크기·정렬·그리기 비용을 줄인다.

## clip 사용 예

```cpp
Actor& panel = scene.Create("Panel", {100, 50});
panel.space = ActorSpace::Screen;
panel.SetClip({0, 0, 240, 160});

Actor& content = scene.Create(panel, "Content", {20, 10});
content.layer = ActorLayer::UI;
content.SetBounds({0, 0, 400, 300});
content.SetClip({0, 0, 200, 200});
content.onDraw = [](Actor& actor, const ActorDrawContext& ctx) {
    auto p = actor.WorldPosition();
    ctx.renderer.DrawSolidQuad(p.x,p.y,p.x+400,p.y,
        p.x+400,p.y+300,p.x,p.y+300,1,0,0,1);
};

ActorDrawContext context{renderer, camera, width, height, time, &renderer};
scene.PrepareRender(context);
scene.Draw(ActorLayer::UI, context);
```

clip도 bounds와 같은 픽셀 오프셋 좌표를 사용한다. clip은 자식에게 상속되고,
자식 clip은 부모 clip을 확장할 수 없다. 빈 clip은 해당 서브트리를 전부 제외한다.
`ClearClip()`은 현재 노드의 clip만 해제하며 부모 clip은 유지한다.
현재 HUD에도 화면 범위 clip을 적용한다.

실제 픽셀 clipping은 Renderer의 OpenGL scissor가 처리한다.
현재 framebuffer의 viewport 크기에 맞춰 논리 픽셀을 변환하고,
기존 scissor 영역과도 교차시킨다. 레이어 렌더가 끝나면 기존 scissor 상태를 복원하므로
후처리·UI·다음 프레임으로 상태가 누출되지 않는다. 테스트용 backend는
`ActorClipTarget`을 구현할 수 있다. 실 렌더에서는 context의 `clipTarget`을 반드시 전달한다.

## API와 수명

- `FirstLevel::GetSceneGraph()`로 사냥터 graph를 얻는다.
- `Create`, `Remove`, `Reparent`, `Find`로 계층을 관리한다.
- `visible`은 자식까지 그리기를 제어하고, `enabled`는 자식까지 갱신을 제어한다.
- `Find`는 같은 이름 중 첫 Actor를 반환한다. 반복되는 이름은 고유 ID가 아니다.
- 게임 규칙은 `ActorCollection<T>` 전용 그룹을 참조하므로 Enemy/Drop은 전용 그룹 안에서 관리한다.
- 충돌·길찾기는 기존 맵 좌표계를 사용한다. 게임 객체 그룹은 원점에 유지한다.
- 렌더 중 위치·bounds·clip 변경은 다음 `PrepareRender`에 반영된다.
  제거·숨김 처리한 노드는 이미 큐에 있더라도 실행하지 않는다.
- 큐는 Actor 수명을 안전하게 유지하며 다음 프레임 준비 때 이전 참조를 해제한다.
- `Stats()`로 캐시 갱신 수, 컬링 순회 노드 수, 제외된 서브트리 수,
  큐에 들어간 Actor 수, 그리기 콜백 실행 수를 확인할 수 있다.
  콜백 실행 수는 GPU draw-call 수와는 다르다.

## 검증

렌더러 배칭·인스턴싱과 CPU/GPU 지속 계측은 [Performance.md](Performance.md)를 참고한다.

```powershell
MSBuild SimpleGame.sln /p:Configuration=Debug /p:Platform=x64
MSBuild tests/SceneGraphTests.vcxproj /p:Configuration=Debug /p:Platform=Win32
./tests/Debug/SceneGraphTests.exe
MSBuild tests/RendererClipTests.vcxproj /p:Configuration=Debug /p:Platform=x64
./tests/x64/Debug/RendererClipTests.exe
```

SceneGraph 테스트: 계층·수명·깊이 정렬, 중첩/빈 clip, 화면 좌표와 카메라 분리,
부모 bounds 밖의 자식, bounds 미지정, 생성·삭제·이동 후 캐시 무효화,
정적 프레임의 캐시 재사용, 화면 밖 객체 1,000개의 서브트리 컬링.

Renderer 테스트: 보이지 않는 Windows OpenGL 창에서 픽셀을 읽어 clip 안쪽은
그려지고 바깥쪽은 그려지지 않는지 확인한다. viewport 배율과 scissor 상태 복원도 확인한다.
OpenGL 3.3을 지원하는 환경이 필요하다.
