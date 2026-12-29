# Refactor Plan

Mục tiêu: biến repo đồ án SE102 thành một codebase platformer 2D có kiến trúc **mô phỏng Unreal Engine** (Object / Actor / Component / World / GameMode…), dùng làm repo học tập.

Nguyên tắc:
- **Giống Unreal về khái niệm và naming, không bê nguyên cơ chế nặng.** Không reflection, không GC, không `UPROPERTY` / Blueprint. Ownership bằng `std::unique_ptr`, lifecycle bằng hàm virtual. Chỉ thêm khái niệm UE khi có chỗ dùng thật trong game này (xem §5 "Không làm / hoãn").
- **Mỗi phase để game build và chơi được**, và được kiểm tra bằng replay (Phase 0b), không chỉ bằng "chơi thử".
- **Mỗi phase = 1 branch / vài commit nhỏ**, review xong mới qua phase sau.
- C++17: `enum class`, `constexpr` thay `#define`, không `using namespace std` trong header.

---

## 1. Quy ước

### 1.1 Prefix (theo Unreal)

| Prefix | Dùng cho | Ví dụ |
|---|---|---|
| `U` | Class kế thừa `UObject` nhưng **không** đặt vào world (component, subsystem, asset, game instance) | `UActorComponent`, `UBoxComponent`, `UGameInstance`, `UFlipbook` |
| `A` | Class kế thừa `AActor` (có mặt trong world) | `AActor`, `APawn`, `ACharacter`, `APlayerCharacter`, `AWalkerEnemy` |
| `F` | Struct / class giá trị, không kế thừa `UObject` | `FVector2D`, `FBox2D`, `FHitResult`, `FTimerHandle`, `FDamageEvent`, `FActorHandle` |
| `E` | `enum class` | `ECollisionChannel`, `EMovementMode`, `ERenderLayer` |
| `I` | Interface (chỉ hàm pure virtual) | `IStompable`, `IBumpable`, `IHoldable`, `IInteractable` |
| `T` | Template | `TDelegate<>`, `TMulticastDelegate<>` |
| `b` | Biến bool | `bIsCrouching`, `bCanFly`, `bHidden` |

- Tên class, hàm, biến: **PascalCase** (`MaxWalkSpeed`, `GetActorLocation()`, `BeginPlay()`).
- Tên file **bỏ prefix**: `AActor` → `Actor.h/.cpp`.
- Hằng số: `static constexpr` trong class, hoặc đọc từ config. Không `#define` cho số.

### 1.2 Quy ước riêng của repo (không phải của UE)
- Getter không có side effect (`CLuckyBox::GetIsCollected()` hiện vi phạm).
- Hàm làm thay đổi gameplay đặt tên động từ (`Bump()`, `Collect()`, `Kick()`).
- Class gameplay trong `Source/Game` **không dùng `dynamic_cast`** (số lượng mục tiêu = 0). `Cast<T>()` chỉ dùng trong `Source/Engine`.

### 1.3 Cấu trúc thư mục

```
SuperMario/
  Source/
    Engine/                 ← không biết gì về gameplay
      Core/                 FVector2D, FBox2D, delegates, FActorHandle, log
      GameFramework/        UObject, AActor, APawn, ACharacter, AController, APlayerController,
                            AGameModeBase, AGameStateBase, AHUD, UGameInstance
      Components/           UActorComponent, USceneComponent, UBoxComponent,
                            USpriteComponent, UFlipbookComponent,
                            UMovementComponent, UPlatformerMovementComponent, UCameraComponent
      World/                UWorld, ULevel, FTileMap, FTimerManager, level loader
      Physics/              FCollisionSystem, channels/responses, sweep, tile collision
      Rendering/            D3D10 device, UTexture, USprite, UFlipbook, render queue
      Input/                FInputAction, FInputMap, UInputComponent
      Engine/               UGameEngine (window, main loop), UAssetManager
    Game/                   ← gameplay, phụ thuộc Engine
      Framework/            APlatformerGameMode, AWorldMapGameMode, ATitleGameMode,
                            APlatformerGameState, APlatformerPlayerController,
                            UPlatformerGameInstance, APlatformerHUD
      Player/               APlayerCharacter, UPowerForm*
      Enemies/              AEnemyBase, AWalkerEnemy, AShellEnemy, APlantEnemy, AFireball
      Pickups/              APickupBase, ACoin, APowerUpPickup
      Blocks/               ABlockBase, AItemBlock, ABreakableBlock, ASwitchBlock
      World/                ALevelExit, ALevelGoal, AWarpVolume, AKillVolume, ACameraBoundsVolume, AWorldMapNode
      Effects/              AEffectActor
      Legacy/               code C* cũ trong lúc chuyển đổi (xoá dần)
  Content/                  textures, sprite/anim defs, maps, config
  Tools/                    replay compare, map converter
```

Lưu ý khi di chuyển file (Phase 2):
- Phải sửa danh sách `ClCompile` / `ClInclude` trong `.vcxproj` và cả `.vcxproj.filters`.
- Phải sửa include paths (`$(ProjectDir)Source\Engine;...`).
- Phải sửa đường dẫn tương đối `..\packages\...` của NuGet D3DX.
- Asset (`*.txt`, `textures/`) đang được load **tương đối theo working directory**. Khi chuyển sang `Content/`, đặt `LocalDebuggerWorkingDirectory` và resolve đường dẫn qua `UAssetManager` từ một root duy nhất.

---

## 2. Kiến trúc đích

### 2.1 Phân cấp class

```
UObject
 ├─ AActor                         RootComponent, Tick, BeginPlay/EndPlay, Destroy, RenderLayer
 │   ├─ APawn                      có thể bị Controller possess
 │   │   └─ ACharacter             UBoxComponent + UPlatformerMovementComponent + UFlipbookComponent
 │   │       ├─ APlayerCharacter
 │   │       └─ AEnemyBase → AWalkerEnemy, AShellEnemy   (AI viết thẳng trong Tick, không có AAIController)
 │   ├─ AController
 │   │   └─ APlayerController      input → Pawn
 │   ├─ AGameModeBase              luật chơi của map hiện tại
 │   ├─ AGameStateBase             trạng thái của màn (đồng hồ, xu, điểm, form hiện tại — chỉ 1 người chơi nên gộp PlayerState vào đây)
 │   ├─ AHUD                       vẽ UI
 │   └─ actor gameplay khác        APlantEnemy, AItemBlock, ACoin, ALevelExit, …
 ├─ UActorComponent                logic gắn vào actor, có TickComponent
 │   ├─ USceneComponent            vị trí tương đối, AttachToComponent(parent, offset)
 │   │   ├─ UBoxComponent          collision AABB, channel/response, OnHit/OnBeginOverlap
 │   │   ├─ USpriteComponent / UFlipbookComponent
 │   │   └─ UCameraComponent
 │   └─ UMovementComponent
 │       └─ UPlatformerMovementComponent   gravity, walk/run/jump, ground check, P-meter
 ├─ UWorld                         actors, FTimerManager, FCollisionSystem, GameMode, world clock
 ├─ ULevel                         tile layers, collision tiles, danh sách spawn
 ├─ UGameInstance                  sống suốt game: mạng, màn đã qua, save/load, OpenLevel
 └─ asset: UTexture, USprite, UFlipbook
```

### 2.2 Vòng đời và thứ tự trong một frame

```
UGameEngine::Run
  └─ accumulator; mỗi step cố định 16 ms (FixedDtMs = 16, kiểu int):
       UWorld::Tick(16)
         1. Input: snapshot bàn phím → APlayerController::ProcessInput → hàm đã bind
         2. WorldTimeMs += 16; FTimerManager::Tick; flipbook đọc WorldTimeMs
         3. Tick actor + component theo thứ tự:
              a. PrePhysics   (controller, AI ra quyết định, set velocity)
              b. Physics      (mỗi actor có movement: sweep trục X rồi trục Y, như CCollision::Process hiện tại)
              c. PostPhysics  (component attach cập nhật theo parent: tail hitbox, mai đang bị cầm, camera)
         4. Dispatch OnComponentHit / BeginOverlap / EndOverlap đã gom trong step
         5. Flush: actor spawn trong step được thêm vào world (BeginPlay);
            actor Destroy() bị xoá (EndPlay)
       UWorld::Render: camera → tile layers → actors sort theo (RenderLayer, spawn order) → AHUD::DrawHUD
```

Quy tắc:
- **Spawn trong lúc tick là deferred.** `SpawnActor` đưa actor vào `PendingAdd`, actor bắt đầu tick từ step sau. Constructor không bao giờ tự thêm mình hay thêm actor khác vào world (hiện `CKoopas` tạo `CCheckFall` qua `AddObject`, `CMario::AddHitBox` cũng vậy). Actor con được tạo trong `BeginPlay` hoặc là component.
- **Thứ tự khởi tạo:** constructor tạo component → world đăng ký component (`OnRegister`) → `BeginPlay` của actor → `BeginPlay` của component.
- **Destroy** chỉ đánh dấu; xoá thật ở bước Flush.
- **Tham chiếu chéo** dùng `FActorHandle { uint32 Index; uint32 Serial; }`. `UWorld::Resolve(handle)` trả `nullptr` nếu actor đã bị xoá. Đây là bản thay `TWeakObjectPtr` khi không có GC, dùng cho mai đang bị cầm, mục tiêu của plant, v.v.
- **Draw order** do `ERenderLayer` (`Background`, `Tiles`, `Blocks`, `Items`, `Enemies`, `Player`, `Effects`, `Foreground`, `HUD`) quyết định, không còn phụ thuộc thứ tự trong vector.

### 2.3 Spawn theo tên

```cpp
AWalkerEnemy* E = GetWorld()->SpawnActor<AWalkerEnemy>(Location);
AActor* A = GetWorld()->SpawnActorByName("PowerUpPickup", Location, Params);  // từ data
```
- `FActorClassRegistry`: map `string → factory`, đăng ký bằng `REGISTER_ACTOR_CLASS(AWalkerEnemy)`. Không làm `TSubclassOf`.

### 2.4 Collision

**Tile và actor là hai thứ khác nhau:**
- *Tile collision* (trong `ULevel`): `Solid`, `OneWay` (chỉ chặn khi đi từ trên xuống và đáy box cũ nằm trên mặt tile). Ground, platform và ống nằm ở đây. Chúng không phải actor.
- *Actor collision* (`UBoxComponent`): block (`AItemBlock`, `ABreakableBlock`), enemy, pickup, projectile, trigger volume.

**Channel và response:**
- `ECollisionChannel`: `WorldStatic`, `WorldDynamic`, `Pawn`, `Enemy`, `Pickup`, `Projectile`, `Trigger`.
- `ECollisionResponse`: `Ignore` / `Overlap` / `Block` cho từng channel, có preset (`BlockAll`, `Pickup`, `TriggerPawn`, `EnemyBody`, `PlayerAttack`).
- `Block` → movement dừng lại + `OnComponentHit(FHitResult{Normal, Other, Time})`.
- `Overlap` → `BeginOverlap` / `EndOverlap`. Đây là bản thay cơ chế "inside" `t == -0.5f` hiện nay (`Collision.cpp:374`): overlap là kiểm tra AABB giao nhau, không phải sweep.

**Quy tắc bắt buộc:**
- Bỏ qua target `bHidden || !bCollisionEnabled || pending kill`. Hiện tại `CCollision::Scan` không lọc; `GetBoundingBox` có lúc return sớm và để `l/t/r/b` chưa khởi tạo.
- Không tự va chạm với chính mình.
- Mỗi step: sweep trục X rồi trục Y, giữ đúng cách `Process` hiện tại để cảm giác không đổi, rồi mới thêm channel.
- Ground check: `bIsOnGround` = có hit với `Normal.Y < 0` trong step, **hoặc** probe 1px xuống dưới chạm Solid/OneWay. Bản probe này thay cách reset `isOnPlatform` mỗi frame hiện nay.
- Broadphase: bắt đầu bằng danh sách actor trong vùng camera + margin; chỉ thêm spatial hash khi đo thấy chậm. `CCollisionEvent` hiện được `new/delete` cho mỗi cặp mỗi frame; thay bằng mảng giá trị dùng lại.
- Query: `UWorld::SweepBox`, `OverlapBox`, `IsSolidAt(point)` (enemy dò mép vực → xoá `CCheckFall`).

**Các trường hợp đặc biệt:**
- *Tail attack:* `UBoxComponent` attach vào player với offset theo hướng, preset `PlayerAttack` (chỉ overlap `Enemy` + `WorldDynamic`), bật/tắt bằng timer.
- *Mai đang bị cầm:* attach vào player (`PostPhysics`), tắt movement và tắt block với Pawn, vẫn overlap `Enemy` để giết khi va vào.
- *Mai đang trượt:* movement bình thường, có `Enemy` overlap → `ApplyDamage(Shell)`, block tường → đảo chiều.

### 2.5 Damage và tương tác

```cpp
struct FDamageEvent { EDamageType Type; /* Stomp, Tail, Shell, Fire, Bump, Fall */ int Direction; };
virtual float AActor::TakeDamage(float Amount, const FDamageEvent&, AController* Instigator, AActor* Causer);
UGameplayStatics::ApplyDamage(Target, Amount, Event, Instigator, Causer);
```
- Mỗi actor tự quyết phản ứng của mình trong `TakeDamage`.
- Interface: `IStompable` (có cho dẫm không, độ nảy), `IBumpable` (khối bị đội từ dưới / bị mai đâm), `IHoldable` (có thể cầm), `IInteractable` (pickup).
- `AActor::GetInterface<IStompable>()` trả con trỏ hoặc `nullptr`: mỗi class override `QueryInterface(EInterfaceId)`, không dùng RTTI.

### 2.6 Delegate, timer, world time

- `TDelegate<Sig>`, `TMulticastDelegate<Sig>`: bind lambda hoặc member, `Broadcast`, `RemoveAll(owner)`. Owner được gỡ ở `EndPlay`.
- `FTimerManager`: `SetTimer(FTimerHandle&, Callback, DelayMs, bLoop)`, `ClearTimer`, `IsTimerActive`, chạy theo `WorldTimeMs`. Pause = world không tick, nên timer và animation dừng theo.
- `CAnimation` (`Animation.cpp:19`) và mọi timer trong object đang dùng `GetTickCount64()`; tất cả chuyển sang `WorldTimeMs`.

### 2.7 Input

- `FInputAction` (`Move`, `Jump`, `Run`, `Crouch`, `Pause`, `Confirm`, `Debug*`) và `FInputMap` (phím DirectInput → action, đọc từ config).
- Mỗi step có snapshot `Pressed` / `Released` / `Held`; snapshot này cũng là dữ liệu được ghi lại để replay (Phase 0b).
- `UInputComponent::BindAction(Action, EInputEvent::Pressed, this, &APlatformerPlayerController::OnJump)`.
- Controller gọi API của pawn đang possess (`Move(float)`, `Jump()`, `StopJumping()`, `SetRunning(bool)`, `Attack()`).

### 2.8 GameMode / GameState / GameInstance

| Class | Sống bao lâu | Trách nhiệm |
|---|---|---|
| `UPlatformerGameInstance` | Cả game | Mạng, màn đã qua, save/load, `OpenLevel(name)` + fade transition |
| `APlatformerGameMode` | 1 map màn chơi | Spawn player; xử lý chết (trừ mạng, về world map hoặc game over); qua màn; quy tắc power-up theo form (`PowerUpFor(form)`) |
| `AWorldMapGameMode` | Map world map | Đi giữa `AWorldMapNode`, vào màn |
| `ATitleGameMode` | Map tiêu đề | Menu bắt đầu |
| `APlatformerGameState` | 1 map | Đồng hồ, xu, điểm, form người chơi; delegate `OnCoinsChanged`, `OnScoreChanged`… |
| `APlatformerHUD` | 1 map | Vẽ thanh trạng thái, P-meter, menu game over / pause |

GameMode được chọn theo map (property trong file map), thay cho `if (id == SCENE_X)`.

---

## 3. Bảng ánh xạ code cũ → mới

| Hiện tại | Mới |
|---|---|
| `CGame` | `UGameEngine` (window, D3D, loop, fixed step) + `UGameInstance` |
| `CScene` / `CPlayScene` | `UWorld` + `ULevel`; luật theo map → `AGameModeBase` con |
| `CGameObject` | `AActor` + components |
| `CMario` | `APlayerCharacter` + `APlatformerPlayerController` + `UPlatformerMovementComponent` + `UPowerForm` |
| `CSampleKeyHandler` | `FInputMap` + `UInputComponent` trong controller |
| `CGoomba` | `AWalkerEnemy` (+ `UWingComponent`) |
| `CKoopas` | `AShellEnemy` (`IStompable`, `IHoldable`) |
| `CCheckFall` | xoá → `UWorld::IsSolidAt` |
| `CPiranhaPlant` / `CFireBall` | `APlantEnemy` / `AFireball` |
| `CHitBox` | `UBoxComponent` attach vào player |
| `CLuckyBox` | `AItemBlock` (`IBumpable`, nội dung = tên class trong data) |
| `CBrick` (gold) / `CHiddenButton` | `ABreakableBlock` / `ASwitchBlock` |
| `CCoin`, `CMushroom`, `CSuperLeaf` | `ACoin`, `APowerUpPickup` |
| `CRandomGadget` / `CPortal` | `ALevelGoal` / `ALevelExit` |
| `CTeleport` | `AWarpVolume` |
| `CGround`, `CPlatform` | tile collision trong `ULevel` |
| `CEffects` + `CObjectPool` | `AEffectActor` spawn/destroy bình thường (pool chỉ thêm khi đo thấy cần) |
| `CDataManager` | `UPlatformerGameInstance` (tiến trình qua các màn) + `APlatformerGameState` (đồng hồ của màn) — đã làm |
| `CPlayer` (HUD), `COverGameMenu` | `APlatformerHUD` |
| `CIntroScene`, `CPath` | `AWorldMapNode` + `AWorldMapGameMode` + `AWorldMapPawn` |
| `CCollision` | `FCollisionSystem` |
| `Grid` | xoá (dead code) |
| `CTextures`, `CSprites`, `CAnimations` | `UAssetManager` + `UTexture` / `USprite` / `UFlipbook` |

---

## 4. Các phase

> **Tiến độ (2026-12-25):** Phase 0a, 0b, 1, 2 xong; Phase 3 đang làm (branch `refactor/phase-0a` → `0b` → `1` → `2` → `3`). Chi tiết ở mục 9.

### Phase 0a — Build và dọn bug
- [ ] Build CLI: `nuget restore SuperMario.sln` (`msbuild -restore` không xử lý `packages.config`), sau đó `msbuild SuperMario.sln /p:Configuration=Debug /p:Platform=x64`. Ghi lệnh vào README.
- [ ] Bỏ cấu hình Win32 (không khai báo `d3d10/dinput8` lib); chỉ giữ x64.
- [ ] **`virtual ~CGameObject()`**. Hiện destructor không virtual (`GameObject.h:85`), nên mọi `delete obj` là UB và destructor con không chạy.
- [ ] `CPlayScene::Update`: coObjects của mỗi object = tất cả object trừ chính nó. Hiện code bỏ `objects[0]`; với `scene01.txt` đó là viên brick tường (`-8,320`), còn Mario lại nằm trong coObjects của chính mình.
- [ ] `CCollision::Scan` bỏ qua target `!IsEnable() || IsDeleted()` và bỏ qua chính `objSrc`. Mọi `GetBoundingBox` luôn ghi đủ 4 giá trị (`CKoopas`, `CMario`, `CHitBox` đang return sớm).
- [ ] Clamp `dt ≤ 32 ms` trong main loop. Thêm overlay debug hiển thị dt, FPS, số object.
- [ ] Sửa bug logic:
  - [ ] `CLuckyBox::GetIsCollected()` đổi state → tách `Bump()`.
  - [ ] `CKoopas::GetBoundingBox`: `else if (PARAKOOPAS_STATE_FLY_LEFT)` luôn true, nhánh bị lặp, `FLY_RIGHT` không được xử lý.
  - [ ] `CHitBox::OnCollisionWithKoopas` so `state` của hitbox thay vì của koopas (`HitBox.cpp:66`); `|| HIDE_MOVING` thừa (`:62`).
  - [ ] Parakoopa đáp đất bên phải gọi `FLY_RIGHT` thay vì `WALKING_RIGHT` (`Koopas.cpp:100`).
  - [ ] Chuyển scene sau khi chết chỉ xảy ra vì `KeyState` gọi `SetState` mỗi frame (`Mario.cpp` `SetState`) → kiểm tra trong `Update`.
  - [ ] So sánh float `abs(vx) == MARIO_RUNNING_SPEED` (8 chỗ) → so với ngưỡng.
  - [ ] Timer `ULONGLONG` dùng `-1` làm "chưa bắt đầu" → `now - start` tràn về số nhỏ, nên timer bị coi như hết hạn ngay. Thêm cờ active hoặc dùng `0`.
  - [ ] Camera: `if (150 < cy) cy = 255` là snap chứ không phải clamp.
  - [ ] `hud` vừa nằm trong `objects` vừa được `hud->Update(dt)` riêng → update 2 lần mỗi frame.
- [ ] Sửa leak và ownership:
  - [ ] `Unload` không delete `listPaths`.
  - [ ] `listStaticObjects` chỉ vào `objects` nhờ một dòng `OBJECT_TYPE_PIPE` (21): không có dòng nào thì leak, có 2 dòng thì double delete. Đổi thành luôn được thêm khi load map.
  - [ ] `hud`, `gameOverMenu`, `hiddenbutton` không được reset trong `Unload`.
  - [ ] `CObjectPool::getEffect()` gọi `front()` trên list rỗng nếu `startInit` chưa chạy; `~CObjectPool` delete các effect mà scene đã sở hữu.
  - [ ] Xoá TODO cũ trong `Unload`: sprite và animation **đã** được giải phóng ở `CGame::SwitchScene`.
- [ ] Xoá `Grid.*` (dead code, chỉ được include ở `PlayScene.h`).
- [ ] Phím debug (`1/2/3/0/U/P/T/I`) bọc trong `#ifdef _DEBUG`.
- [ ] Ghi chú phòng ngừa, chưa phải bug hiện tại:
  - `heldKoopas` chỉ dangling khi unload scene vì hiện không có code nào `Delete()` koopas. Reset nó trong `Unload`.
  - `RenderMap` hiện không đọc ngoài mảng nhờ camera clamp `2495`. Khi clamp chuyển sang data (Phase 6) thì phải giới hạn cột theo `numsColInMap`.

**Xong khi:** `nuget restore` + `msbuild` x64 build sạch; chạy hết màn 1, sang world map, game over → continue mà không crash.

### Phase 0b — Regression harness
- [ ] Recorder: mỗi frame ghi `{frame, dt, keyBitmask}` ra `Saved/Replays/*.rep`.
- [ ] Player replay: đọc file, cấp dt và phím từ file thay vì từ thiết bị (`--replay <file>`).
- [ ] State hash mỗi frame: Mario `x, y, vx, vy, state, level`, xu, mạng, số object → ghi `*.log`.
- [ ] `Tools/compare_replay.py golden.log new.log` báo frame đầu tiên lệch.
- [ ] Ghi các replay golden: chạy hết màn 1; lấy mai đá trúng Goomba; quất đuôi phá gạch; bay; chết rơi xuống hố; vào phòng bí mật.

Trước Phase 1, replay vẫn có thể lệch vì `CAnimation` và timer dùng giờ thật. Ở phase này chỉ coi log là tham khảo; nó trở thành golden thật từ Phase 1.

**Xong khi:** replay cùng file 2 lần cho log giống nhau trên những trường không phụ thuộc timer.

### Phase 1 — Fixed timestep và world time
- [ ] Tách main loop khỏi `main.cpp` vào `UGameEngine` (chỉ phần loop/window; `CPlayScene` vẫn là "world" trong phase này).
- [ ] Fixed step `16 ms` (int), accumulator, tối đa 4 step mỗi frame. 16 ms gần với dt thực tế hiện nay (~15.6 ms, do độ phân giải `GetTickCount64`), nên giữ được cảm giác điều khiển.
- [ ] `WorldTimeMs` + `FTimerManager`; chuyển `CAnimation` và toàn bộ timer `GetTickCount64()` trong object (Mario 7 timer, Koopas, Goomba, Plant, LuckyBox…) sang world time.
- [ ] Kiểm tra các chỗ **gán** vận tốc theo dt (`vy = ay * dt`: `Coin.cpp:38-39`, `FireBall.cpp:49-50`, `Effects.cpp:88`, `PiranhaPlant.cpp:44`, `SuperLeaf.cpp:40`). Sửa thành vận tốc cố định hoặc tích phân đúng, rồi chỉnh hằng số cho khớp.
- [ ] Pause = không tick world; xoá `PauseGame` / `SetIsDynamicObject`.
- [ ] Chỉnh hằng số nếu cần, rồi **ghi lại toàn bộ replay golden**.

**Xong khi:** `grep GetTickCount64 SuperMario/*.cpp` chỉ còn trong `UGameEngine`; replay golden ổn định 100% (chạy 2 lần cho log giống hệt); pause dừng cả animation và timer.

### Phase 2 — Engine core và UWorld
- [ ] Tạo cây `Source/Engine`, `Source/Game`, `Content`, `Tools`; chuyển file cũ vào `Source/Game/Legacy`; sửa `.vcxproj`, filters, include paths, đường dẫn NuGet, working directory và root asset.
- [ ] Core: `FVector2D`, `FBox2D`, `TDelegate`, `TMulticastDelegate`, `FActorHandle`, `LOG(Category, Verbosity, ...)`.
- [ ] `UObject`, `AActor`, `UActorComponent`, `USceneComponent` (attach + offset).
- [ ] `UWorld`: `SpawnActor<T>` deferred, destroy cuối step, thứ tự tick PrePhysics/Physics/PostPhysics, `FTimerManager` chuyển vào world, `ERenderLayer`.
- [ ] **Không bọc từng object cũ.** `UWorld` giữ một `LegacyObjects` list (chính `CPlayScene::objects`) và tick nó trước actor mới bằng code update/collision hiện tại; render legacy ở layer tương ứng. Object cũ vẫn dùng `CPlayScene` như trước.
- [ ] Unit test (Microsoft Native Unit Test): `FBox2D`, delegate, timer, handle serial, deferred spawn/destroy.

**Xong khi:** replay golden khớp; một `AActor` test (vd. hộp quay) spawn và destroy được trong lúc tick mà không làm hỏng iteration.

### Phase 3 — Components, collision, rendering, input
- [ ] `FCollisionSystem`: port swept AABB từ `CCollision` (giữ sweep X rồi Y), tile collision `Solid` / `OneWay`, channel/response/preset, hit/overlap events, `SweepBox`, `OverlapBox`, `IsSolidAt`, bỏ cấp phát `new` mỗi cặp.
- [ ] Va chạm giữa legacy object và actor mới: actor mới đăng ký một proxy `CGameObject` mỏng vào coObjects, và ngược lại. Lớp cầu nối này chỉ sống đến hết Phase 5.
- [ ] `UAssetManager` + `UTexture` / `USprite` / `UFlipbook` (bọc `CTextures` / `CSprites` / `CAnimations`).
- [ ] **Pipeline animation (pre-process), thay cho việc cắt frame bằng tay.** Hiện nay mỗi nhân vật là một ảnh lớn, còn toạ độ từng frame (`goomba.txt`: `[SPRITES]` id + left/top/right/bottom) và animation (`[ANIMATIONS]` id + frame + thời gian) được gõ tay, gọi bằng id số (`ID_ANI_GOOMBA_WALKING`). Thay bằng:
  - **Tool** `Tools/Animation/` (CLI Python + Pillow; sau này có thể đóng gói `.exe`), chạy trước khi build/chạy game:
    1. `slice`: đọc sprite sheet, tự tìm frame theo màu nền/alpha (các vùng liền nhau), ghi ra danh sách rect đề xuất kèm ảnh xem trước có đánh số để người chọn.
    2. Một file nguồn nhỏ cho mỗi nhân vật, viết tay một lần, `Content/Source/Characters/Goomba.anim.json`: sheet, tên animation → các frame (số thứ tự từ bước `slice` hoặc rect), thời gian, loop, pivot (mặc định: tâm, giống quy ước hiện tại).
    3. `build`: kiểm tra rect nằm trong ảnh, frame không rỗng, tên không trùng; cắt và ghép frame của từng nhân vật vào một atlas gọn; ghi mỗi animation một file nhỏ `Content/Flipbooks/Goomba/Walk.flipbook` (JSON: atlas, rect, pivot, thời gian từng frame, loop); xuất contact sheet / GIF xem trước để review.
    4. `import-legacy`: chuyển một lần các file `*.txt` hiện có sang file nguồn mới, để không phải đo lại frame bằng tay; so sánh pixel từng frame cũ ↔ mới để chứng minh không đổi.
  - **Game:** `UAssetManager` nạp `.flipbook` theo tên (`"Goomba/Walk"`), `UFlipbookComponent::Play("Walk")` thay cho id số. Bản Debug báo lỗi khi thiếu animation. Trong lúc chuyển, `CAnimations` cũ vẫn chạy song song cho class chưa chuyển.
  - **Kiểm tra:** chỉ ảnh hưởng hình, không đổi state log; dùng ảnh chụp của script automation so với ảnh trước khi đổi (cùng frame, cùng pixel).
- [ ] `USpriteComponent`, `UFlipbookComponent`:
  - Giữ quy ước hiện tại: sprite neo ở **tâm** và vị trí được `floor` (`Sprite.cpp:39-47`); tile vẽ tại `j*16` như tâm, nên cả world lệch nửa tile.
  - Hợp nhất 2 đường vẽ: `CSprite::Draw(x,y)` trừ camera còn `Draw(x,y,alpha)` → `CGame::Draw` thì không.
  - **Spike:** flip bằng scale X âm trong D3DX10 sprite (kiểm tra culling). Nếu không được thì flip bằng texcoord.
- [ ] Render queue sort theo `ERenderLayer`.
- [ ] `UMovementComponent`, `UPlatformerMovementComponent` (`EMovementMode::Walking / Falling / Flying`, ground probe), thông số đọc từ `Content/Config/Movement.ini`, giá trị mặc định = hằng số hiện tại.
- [ ] `FInputMap`, `UInputComponent`, `APawn`, `ACharacter`, `AController`, `APlayerController`.

**Xong khi:** replay golden khớp; một `ACharacter` test đi, nhảy và đứng trên platform một chiều bằng hệ thống mới.

### Phase 4 — Player
- [ ] `APlayerCharacter` + `APlatformerPlayerController`.
- [ ] State gameplay `EPlayerAction` (Idle, Walk, Run, Skid, Jump, Fall, Crouch, Kick, Hold, Attack, Fly, Transform, Dead, AutoWalk, Pipe), chuyển state ở một hàm duy nhất; xoá các cờ `isSitting / isAttack / isKick / isFly / allowFly / aniFly / inTransform / transformSmallToBig / autoMoving`.
- [ ] `UPowerForm` (strategy): `USmallForm`, `UBigForm`, `UTailForm`. Mỗi form cung cấp kích thước box, bộ flipbook, `CanAttack()`, `CanFly()`, `GetFormOnDamaged()`. Đổi form thì giữ nguyên vị trí chân.
- [ ] P-meter và bay trong movement component; tail attack = `UBoxComponent` attach; cầm mai = attach + `FActorHandle`.
- [ ] Chết → `APlatformerGameMode::HandlePlayerDeath`.
- [ ] Xoá `CMario`, `CSampleKeyHandler`.
- [ ] Ghi lại replay golden: có thể hơi lệch vì vật lý mới → so sánh có tolerance cho vị trí (±1px) và giống hệt cho sự kiện (chết, ăn item, qua màn).

**Xong khi:** mọi replay golden đạt; `PlayerCharacter.cpp` < 400 dòng; `grep dynamic_cast Source/Game/Player` = 0.

### Phase 5 — Actors gameplay
- [ ] `FDamageEvent`, `TakeDamage`, `UGameplayStatics::ApplyDamage`, các interface `IStompable`, `IBumpable`, `IHoldable`, `IInteractable`.
- [ ] Enemy: `AEnemyBase`, `AWalkerEnemy` (+ `UWingComponent`), `AShellEnemy`, `APlantEnemy`, `AFireball`.
- [ ] Block: `ABlockBase`, `AItemBlock`, `ABreakableBlock`, `ASwitchBlock`.
- [ ] Pickup: `APickupBase`, `ACoin`, `APowerUpPickup`.
- [ ] World: `ALevelGoal`, `ALevelExit`, `AWarpVolume`, `AKillVolume`, `ACameraBoundsVolume`.
- [ ] `AEffectActor`.
- [ ] Xoá class `C*` tương ứng, xoá proxy legacy và `LegacyObjects` list.

**Xong khi:** mọi replay golden đạt; `grep dynamic_cast Source/Game` = 0; thư mục `Legacy/` chỉ còn loader map và `CPlayScene`.

### Phase 6 — World theo dữ liệu
Bước 1: giữ loader txt hiện tại, chỉ thêm dữ liệu còn thiếu.
- [ ] Bảng `TileId → Solid/OneWay` ra file `Content/Maps/tileset_1.collision` (thay `switch` trong `LoadObjectsFromMap`).
- [ ] Object line dùng **tên class** (`WalkerEnemy 320 384`) thay `OBJECT_TYPE_*`, spawn qua `FActorClassRegistry`.
- [ ] Section `[VOLUMES]`: camera bounds, kill zone, warp, exit (thay `2495/255/2048/416/624` và toạ độ teleport).
- [ ] Section `[GAMEMODE]`.
- [ ] Các GameMode: `APlatformerGameMode`, `AWorldMapGameMode` (chuyển `[PATHOVERWORLD]` thành `AWorldMapNode`), `ATitleGameMode`; `UGameInstance::OpenLevel(name)`.
- [ ] Xoá `CPlayScene`, `CScene`, scene ID trong `Define.h`, `OBJECT_TYPE_*` trong `AssetIDs.h`.

Bước 2 (tuỳ chọn): Tiled.
- [ ] Converter Python: `scene_1_map.txt` + bảng collision + object/volume → `.tmj`. Phải giữ offset nửa tile, map sprite ID global `ID_SPRITE_TILE + index`, và bao gồm cả `sceneintro.txt` và `scenetitle.txt`.
- [ ] Loader `.tmj` (nlohmann/json vendored) song song với loader txt; chọn theo đuôi file.

**Xong khi:** thêm một màn mới chỉ cần file map + một dòng trong danh sách map, không sửa C++; replay golden đạt trên map đã convert.

### Phase 7 — Hoàn thiện
- [x] Save/load (`Saved/SaveGame.json`, `FSaveGame`): lưu khi mở bản đồ, nạp lúc khởi động. Dữ liệu ở `UPlatformerGameInstance`.
- [x] HUD dùng delegate thay cho polling (`UPlatformerGameInstance::OnProgressChanged` / `OnCardsChanged`); thời gian lấy từ `APlatformerGameState`.
- [x] Tách `CDataManager`: tiến trình vào `UPlatformerGameInstance`, đồng hồ màn vào `APlatformerGameState` (quyết định ghi trong HANDOVER).
- [x] Pause / game over overlay trong HUD: lớp tối 50% (`FRenderer::DrawScreenTint`), HUD vẽ menu game over trên đó (`AOverGameMenu::DrawMenu`). Tắt khi chạy automation trừ khi có `--overlay`.
- [x] Âm thanh XAudio2 (`FAudioSystem`), hiệu ứng tự tổng hợp (`Tools/Audio/make_sfx.py`), phát ở chỗ xảy ra sự kiện.
- [x] Rebinding phím (`Content/Config/Input.ini`, `FInputConfig`), tay cầm XInput (nút là phím, `EGamepadKey`).
- [x] Fade-in sau khi chuyển màn (`FRenderer::StartFadeIn`, gọi trong `SwitchScene`). Không có fade-out: nó sẽ làm trễ việc chuyển màn và đổi golden.

---

## 5. Không làm / hoãn (tránh cargo cult)

| Khái niệm UE | Quyết định | Lý do |
|---|---|---|
| `AAIController` | Không làm | AI enemy đơn giản, viết trong `Tick` của enemy là đủ |
| `APlayerState` riêng | Gộp vào `APlatformerGameState` | Chỉ có 1 người chơi, không multiplayer |
| `TSubclassOf<T>` | Thay bằng registry theo tên | Không có reflection; data cũng tham chiếu theo tên |
| `TWeakObjectPtr` | Thay bằng `FActorHandle` (index + serial) | Không có GC |
| Subsystems (`UWorldSubsystem`, `UGameInstanceSubsystem`) | Hoãn | Chưa có dịch vụ nào cần; thêm khi có (vd. audio) |
| Enhanced Input (mapping context, trigger, modifier) | Thay bằng `FInputMap` + Pressed/Released/Held | Đủ cho bàn phím và tay cầm |
| `UUserWidget` / UMG | Không làm | HUD vẽ trực tiếp trong `AHUD::DrawHUD` |
| Spatial hash / object pool | Hoãn đến khi đo thấy chậm | Màn hiện tại có vài trăm object |

---

## 6. Cách làm việc

1. Làm lần lượt Phase 0a → 0b → 1 → … → 7; mỗi phase dùng branch `refactor/phase-N-<tên>`.
2. Mỗi commit: build CLI x64 + chạy replay golden. Mỗi PR: thêm chơi thử màn 1.
3. Class cũ chỉ xoá khi class mới đã thay thế hoàn toàn và replay đạt.
4. Unit test cho phần engine thuần (Phase 2 trở đi).

## 7. Rủi ro

- **Fixed timestep** đổi cảm giác điều khiển ở các object đang gán `v = a*dt`. Chọn step 16 ms để gần dt hiện tại nhất, sửa các chỗ gán đó, rồi ghi lại golden.
- **Replay trước Phase 1 không deterministic** (timer và animation dùng giờ thật) → chỉ dùng làm tham khảo cho tới khi Phase 1 xong.
- **Cầu nối legacy ↔ actor mới** (Phase 2–5) có hai hệ thống chạy song song: giữ nó mỏng (một list + proxy collision) và xoá ngay cuối Phase 5.
- **Thay đổi tọa độ khi render**: hệ toạ độ neo ở tâm, lệch nửa tile, có 2 đường vẽ → spike và test trước khi chuyển hàng loạt.
- **Map converter** là phần tốn công nhất → làm bước 1 (giữ loader txt) trước, Tiled là tuỳ chọn.

## 8. Review log

- **7b9fc19:** bản plan đầu tiên theo kiến trúc Unreal.
- **Adversarial review (sm-reviewer):** đã đối chiếu với code và cập nhật:
  - Thêm vào Phase 0a: destructor không virtual; coObjects bỏ `objects[0]` (là viên brick chứ không phải Mario); `Scan` không lọc target disable / chính nó; bounding box chưa khởi tạo; các leak và ownership (`listPaths`, `listStaticObjects` + PIPE, `hud` update 2 lần, `CObjectPool`); `nuget restore` và chỉ giữ x64; xoá `Grid`.
  - Sửa lý do của `heldKoopas` và `RenderMap` (hiện chưa phải bug); bỏ ý "sprite/animation bị leak" vì `SwitchScene` đã giải phóng chúng.
  - Thêm Phase 0b (replay + state hash) và chia lại Phase 1 (fixed step 16 ms + world time, kể cả animation).
  - Bỏ lớp `ALegacyActor` bọc từng object; thay bằng `LegacyObjects` list + proxy collision.
  - Thêm: deferred spawn, thứ tự tick, attach, thứ tự đăng ký component → `BeginPlay`, `ERenderLayer`, tách tile/actor collision, quy tắc one-way, overlap, ground check.
  - Thêm chi tiết rendering (neo tâm, lệch nửa tile, 2 đường vẽ, spike flip) và chi tiết build (`.vcxproj`, NuGet path, working dir).
  - Bỏ hoặc hoãn `AAIController`, `APlayerState`, `TSubclassOf`, subsystems, Enhanced Input, `UUserWidget` (§5).
  - Đổi "done when" thành tiêu chí kiểm tra được (replay, grep = 0, số dòng).

## 9. Đã làm (Phase 0a – 1)

- **Phase 0a:** build CLI x64 (NuGet restore), bỏ Win32; destructor virtual; init `enable`/`dynamicObject`; collision bỏ qua chính nó / object tắt / object không có box (`IsCollisionEnabled`), box luôn được ghi đủ; object tắt không di chuyển; các bug logic (HUD timer x2, tail vs mai, parakoopa, camera snap, chuyển cảnh khi chết, coin của gạch vàng, LuckyBox getter); leak/ownership khi unload; overlay debug (O); view 302x202 thành một hằng số, cửa sổ scale nguyên theo DPI, không resize; xoá `Grid`; phím debug chỉ trong bản Debug.
- **Thêm ngoài kế hoạch:** `FAutomationDriver` (script, inject input, chụp backbuffer) và `FGameClock` (đồng hồ ảo) được làm trước Phase 0b để mọi thay đổi đều kiểm tra được bằng hình và log.
- **Phase 0b:** `--record` / `--replay` (dt, phím, event theo thứ tự, action, frame không có input `D:!`), `--statelog` với hash của mọi object, `Tools/Automation/run_tests.py` + golden cho 6 script (smoke, tail attack, camera, reload, pause, game over). Bản Release chạy hai lần khớp golden của Debug.
- **Phase 1:** bước mô phỏng cố định 16 ms qua accumulator (1–4 bước/frame, input ở bước đầu); pause = world và đồng hồ đứng yên; `UGameEngine` giữ cửa sổ và vòng lặp. `FTimerManager` chuyển sang Phase 2 cùng `UWorld`.
- **Còn mở:** một bản ghi chơi tay thật trong bộ test; `v = a*dt` ở Coin/FireBall/Effects/PiranhaPlant/SuperLeaf (không còn phụ thuộc dt vì dt luôn 16).
- **Phase 1 (sau review):** `Render` không còn ghi trạng thái gameplay (kick); phím giữ xử lý mỗi bước, sự kiện phím ở bước đầu; nhả phím trong lúc pause được giao khi resume; đo thời gian bằng QueryPerformanceCounter.
- **Phase 2 (đang làm):** source chuyển vào `SuperMario/Source/{Engine,Game}` (code cũ ở `Source/Game/Legacy`), chỉ còn x64, `Tools/Project/sync_project.py` đồng bộ `.vcxproj`. Engine core: `FVector2D`, `FBox2D`, `TDelegate`, `TMulticastDelegate`, `LOG`, `UObject`, `AActor`, `UActorComponent`, `USceneComponent` (attach), `UWorld` (spawn/destroy hoãn tới ranh giới bước, tick group, `FActorHandle`, render theo layer), `FTimerManager`; `--selftest` (44 check). `CPlayScene` sở hữu một `UWorld` và tick nó sau object cũ; `AAutomationProbe` + script `world_probe` kiểm tra trong game thật. Thay cho cầu nối `ALegacyActor`/proxy: object cũ vẫn ở danh sách của `CPlayScene`, actor mới ở `UWorld`; va chạm giữa hai bên làm ở Phase 3.
- **Phase 3 (đang làm):**
  - `FCollisionSystem` là bản port 1:1 của `CCollision`; test parity 20.000 tình huống (gồm callback đổi blocking / xoá target / đổi kích thước source, t = 0, t = 1, góc, dt 16/32/64) giống hệt từng bit. Cầu nối `FLegacyCollider` / `FLegacySource`.
  - `UBoxComponent`, `UPlatformerMovementComponent` (đúng thứ tự xử lý của Mario: giảm tốc theo bước, kẹp vận tốc có dấu), `UWorld::GatherColliders` (object cũ + box của actor). `ATestRunner` chạy trong màn 1 và va chạm với địa hình cũ.
  - State log chung cho object cũ và actor (id ổn định, tên bỏ tiền tố C/A, `o=` cho thứ tự cập nhật). Bộ đếm `COVERAGE()` + `expect_coverage` để chứng minh script thật sự chạy qua nhánh xử lý.
  - Script phủ hành vi gameplay (22 script, golden cho từng cái): dẫm Goomba/Koopa/có cánh, mai (cầm, đá, dẫm-đá, vào gạch vàng, LuckyBox, Goomba), sát thương theo từng dạng và untouchable, nấm, lá, coin, LuckyBox, đuôi (Goomba, Koopa, gạch, cây ăn thịt), nút ẩn → gạch thành coin và trở lại, cây ăn thịt và cầu lửa, ống dịch chuyển, cuối màn (gadget → portal). 43/44 điểm `COVERAGE` có script chứng minh; còn `Koopas.PiranhaPlant` (mai trúng cây: cây nằm cao hơn đường mai trượt ở màn 1).
  - 44/44 điểm `COVERAGE` có script; `wait_until` / `place` cho script; actor theo cùng vùng update 300 px như object cũ (`UWorld::SetTickFilter`).
  - Code cũ dùng interface thay cho `dynamic_cast` theo kiểu (`GameplayInterfaces.h`): `IPickup` (coin, nấm, lá, gadget), `IStompable` (Goomba, Koopa, nút ẩn), `IDamageable` + `FDamageEvent{Tail, Shell}` (Goomba, Koopa, cây ăn thịt, gạch, LuckyBox), `IBumpable` (LuckyBox), `IHarmful` (cầu lửa, cây ăn thịt), `ITrigger` (ống, portal). `CMario`, `CHitBox` và phần mai của `CKoopas` không còn dispatch theo kiểu. Code được chuyển nguyên văn, 24 golden giữ nguyên từng byte.
  - `IPressable` cho nút ẩn; bản Debug báo lỗi khi một object có hơn một vai trò mà Mario xử lý.
  - Object cũ va chạm với actor qua `CActorProxy` (`Source/Game/Bridge`): mỗi box của actor có một proxy sống cùng actor, đọc live box/vận tốc/xoá, chèn vào coObjects theo id tạo, vai trò chuyển tiếp sang actor. `FItemFactory` là nơi duy nhất tạo item trong lúc chơi.
  - **Coin đã chuyển:** `ACoin` (`Source/Game/Items`) thay `CCoin` (coin đặt sẵn, coin từ LuckyBox, coin của gạch vàng qua `FActorHandle`). Loader tạo actor theo thứ tự file rồi `FlushPending`; `FBox2D::FromCenter` làm tròn như `GetBoundingBox` cũ. Golden chỉ đổi `o=` (coin rời danh sách cũ).
  - Object cũ và actor update trong một vòng theo order key (actor: id tạo; object cũ: lúc vào danh sách), nên class đã chuyển giữ đúng chỗ trong thứ tự update, va chạm và vẽ. Actor vào world giữa bước thì tick trong bước đó nhưng chưa làm mục tiêu va chạm. Timer chạy đầu bước.
  - **Goomba đã chuyển:** `AGoomba` (`Source/Game/Enemies`) thay `CGoomba` (Goomba, Paragoomba; `IStompable`, `IDamageable` qua proxy; box làm tròn như code cũ cho kích thước lẻ). Golden chỉ đổi `o=`.
  - `ABoxMoverActor` (`Source/Game/Actors`): base chung cho actor di chuyển một box như `CCollision::Process` cũ (Coin, Goomba, Mushroom, SuperLeaf, FireBall, PiranhaPlant, CheckFall, Koopas). **Nấm, lá, cầu lửa đã chuyển:** `AMushroom`, `ASuperLeaf` (`Source/Game/Items`), `AFireBall`, `APiranhaPlant`, `ACheckFall`, `AKoopas` (`Source/Game/Enemies`; Mario giữ mai bằng `FActorHandle` + `IHoldable`; lá giữ nguyên bug cũ: chạm đất thì thôi va chạm và chìm qua sàn). `FItemFactory` tạo cả cầu lửa của cây ăn thịt. Bật cảnh báo C4263 (hàm che hàm virtual).
  - **Block và đối tượng màn đã chuyển** (`Source/Game/Level`, `Source/Game/Player`): `AHitBox`, `AGround`, `APlatform` (`bUseMinOffset`, `bOneWayTop`), `ALuckyBox`, `ABrick`, `AHiddenButton`, `APortal` (`bSymmetric`), `ATeleport`, `ARandomGadget`. `UBoxComponent::BlockingQuery` (blocking tính live), `IPlayer` facade + `FHitInfo`, `CPlayScene::GetMario` là accessor duy nhất cho class player. Golden chỉ đổi `o=`.
  - **Mario đã chuyển:** `AMario` (`Source/Game/Player`) thay `CMario`; vị trí/vận tốc/gia tốc ở actor và box như các mover khác. Golden chỉ đổi `o=`, ảnh chụp giống từng pixel (xem `docs/HANDOVER.md` §5).
  - **Effect, world map, menu, HUD đã chuyển:** `AEffects` + `FEffectPool`, `AIntroScene` / `AIntroSceneEntity`, `AOverGameMenu`, `AHud`. **Cầu nối legacy đã xoá** (`CGameObject`, `CCollision`, `CActorProxy`, `FLegacyCollider`, coObjects); golden giống từng byte.
  - **Input:** `FInputMap`, `UInputComponent`, `AController`, `APlayerController`; `APlatformerPlayerController` thay `CSampleKeyHandler`.
  - **Pipeline animation:** `Tools/Animation/anim.py` (`slice`, `import-legacy`, `build`, `check`), nguồn `Content/Source/Characters/*.anim.json`, đầu ra `Content/Flipbooks/`; `UAssetManager`, `UFlipbook`, `UFlipbookComponent::Play(name)`; macro `ID_ANI_*` đã xoá. Golden và ảnh giống hệt.
  - **Còn lại:** `USpriteComponent` (sprite vẽ thẳng theo tên), render queue theo layer, `Movement.ini`.
- **Phase 4 (đang làm):** `TBoxMover`, `APawn`, `ACharacter`; `APlayerCharacter` thay `AMario`; `UPowerForm` (`USmallForm` / `UBigForm` / `UTailForm`); `UPlayerFlightComponent`; `AGameModeBase` + `APlatformerGameMode::HandlePlayerDeath`; không còn `dynamic_cast` trong `Source/Game/Player`. Golden giống từng byte (chỉ đổi tên log `Mario` → `PlayerCharacter`). Chưa làm: enum `EPlayerAction` (các cờ chồng nhau, sẽ đổi hành vi), đuôi thành component, `PlayerCharacter.cpp` < 400 dòng.
- **Phase 5 (đang làm):** `Cast<T>`, `CPlayScene::GetCurrent`, `UGameplayStatics::ApplyDamage` (không còn `dynamic_cast` trong `Source/Game`); `AGameplayActor` + `AEnemyBase` / `APickupBase` / `ABlockBase`; `Legacy/` chỉ còn loader, `CGame`, `CDataManager`, header id. Golden giống từng byte. Chưa làm: volume (cùng Phase 6), `UWingComponent`.
- **Phase 6 (đang làm):** bảng va chạm tile (`Content/Maps/tileset_1.collision`), `[OBJECTS]` theo tên class (`FActorClassRegistry`), `[LEVEL]` (camera, `killY`; thay cho volume), ống có đích trong file scene, `[GAMEMODE]` (`APlatformerGameMode` / `AWorldMapGameMode` / `ATitleGameMode`). Golden giống từng byte. `UGameInstance::OpenLevel(tên)`, màn tiếp theo trong `[GAMEMODE]`, nút bản đồ trỏ tên màn; hằng `SCENE_*` đã xoá. `CGame` tách thành `FRenderer` / `FInputSystem` / `UGameInstance`; `CPlayScene` thành `ULevel`; `CScene` và key handler đã xoá. Chưa làm: `AWorldMapNode`, Tiled.
- **Phase 7 (xong):** save game, `Input.ini`, XInput, HUD qua delegate, âm thanh XAudio2, fade-in, overlay pause / game over (`9d05265`..). Tất cả tắt khi chạy automation (cờ test: `--save-game`, `--input-ini`, `--sound`, `--fade`, `--overlay`), nên golden giống từng byte và ảnh giống từng pixel. Hành động có nhiều phím: nhấn bởi phím đầu, nhả bởi phím cuối (`APlayerController::InputKey`). `CDataManager` đã xoá: `UPlatformerGameInstance` + `APlatformerGameState`.
