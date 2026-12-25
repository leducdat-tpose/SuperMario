# Refactor Plan

Mục tiêu: biến repo đồ án SE102 thành một codebase platformer 2D có kiến trúc **mô phỏng Unreal Engine** (Object / Actor / Component / World / GameMode…), dùng làm repo học tập.

Nguyên tắc:
- **Giống Unreal về khái niệm và naming, không bê nguyên cơ chế nặng.** Không reflection, không GC, không `UPROPERTY` / Blueprint. Ownership bằng `std::unique_ptr`, lifecycle bằng hàm virtual.
- **Mỗi phase để game build và chơi được.** Không "big bang rewrite": framework mới chạy song song, object cũ được bọc lại rồi chuyển dần.
- **Mỗi phase = 1 branch / vài commit nhỏ**, review xong mới qua phase sau.
- C++17: `enum class`, `constexpr` thay `#define`, không `using namespace std` trong header.

---

## 1. Quy ước (Coding Standard kiểu Unreal)

### 1.1 Prefix

| Prefix | Dùng cho | Ví dụ |
|---|---|---|
| `U` | Class kế thừa `UObject` nhưng **không** đặt vào world (component, subsystem, asset, game instance) | `UActorComponent`, `UBoxComponent`, `UGameInstance`, `UFlipbook` |
| `A` | Class kế thừa `AActor` (có mặt trong world) | `AActor`, `APawn`, `ACharacter`, `APlayerCharacter`, `AWalkerEnemy` |
| `F` | Struct / class giá trị, không kế thừa `UObject` | `FVector2D`, `FBox2D`, `FHitResult`, `FTimerHandle`, `FDamageEvent` |
| `E` | `enum class` | `ECollisionChannel`, `EMovementMode`, `EPowerForm` |
| `I` | Interface (chỉ hàm pure virtual) | `IDamageable`, `IInteractable`, `IBumpable` |
| `T` | Template | `TDelegate<>`, `TMulticastDelegate<>`, `TSubclassOf<>` |
| `b` | Biến bool | `bIsCrouching`, `bCanFly`, `bHidden` |

- Tên class, hàm, biến: **PascalCase** (`MaxWalkSpeed`, `GetActorLocation()`, `BeginPlay()`).
- Tên file **bỏ prefix**: `AActor` → `Actor.h/.cpp`, `UBoxComponent` → `BoxComponent.h/.cpp`.
- Hằng số: `static constexpr` trong class, hoặc đọc từ config. Không `#define` cho số.
- Hàm getter không có side effect. Setter có thể kích hoạt logic phải đặt tên động từ (`Bump()`, `Collect()`), không đặt `SetX`.

### 1.2 Cấu trúc thư mục

```
SuperMario/
  Source/
    Engine/                 ← không biết gì về gameplay
      Core/                 UObject, FName?, delegates, FTimerManager, math (FVector2D, FBox2D), log
      GameFramework/        AActor, APawn, ACharacter, AController, APlayerController,
                            AGameModeBase, AGameStateBase, APlayerState, AHUD, UGameInstance
      Components/           UActorComponent, USceneComponent, UBoxComponent,
                            USpriteComponent, UFlipbookComponent, UMovementComponent,
                            UPlatformerMovementComponent, UCameraComponent
      World/                UWorld, ULevel, UWorldSubsystem, FTileMap, level loader
      Physics/              FCollisionSystem, channels/responses, sweep, spatial hash
      Rendering/            D3D10 device, UTexture, USprite, UFlipbook, render queue
      Input/                UInputAction, UInputMappingContext, UEnhancedInputComponent
      Engine/               UGameEngine (window, main loop), UAssetManager
    Game/                   ← gameplay, phụ thuộc Engine
      Framework/            APlatformerGameMode, AWorldMapGameMode, ATitleGameMode,
                            APlatformerGameState, APlatformerPlayerState,
                            APlatformerPlayerController, UPlatformerGameInstance, APlatformerHUD
      Player/               APlayerCharacter, UPowerForm*, player states
      Enemies/              AEnemyBase, AWalkerEnemy, AShellEnemy, APlantEnemy, AFireball
      Pickups/              APickupBase, ACoin, APowerUpPickup
      Blocks/               ABlockBase, AItemBlock, ABreakableBlock, ASwitchBlock
      World/                ALevelExit, AWarpVolume, AKillVolume, ACameraBoundsVolume, AWorldMapNode
      Effects/              AEffectActor, UEffectSubsystem
      Legacy/               code C* cũ trong lúc chuyển đổi (xoá dần)
  Content/                  texture, sprite/anim defs, maps (.tmj), config
```

`.vcxproj.filters` sẽ theo đúng cây thư mục này.

---

## 2. Kiến trúc đích

### 2.1 Phân cấp class

```
UObject
 ├─ AActor                         Transform (qua RootComponent), Tick, BeginPlay/EndPlay, Destroy
 │   ├─ APawn                      có thể bị Controller possess
 │   │   └─ ACharacter             UBoxComponent (capsule 2D) + UPlatformerMovementComponent + UFlipbookComponent
 │   │       ├─ APlayerCharacter
 │   │       └─ AEnemyBase → AWalkerEnemy, AShellEnemy
 │   ├─ AController
 │   │   ├─ APlayerController      input → Pawn
 │   │   └─ AAIController          (tuỳ chọn, cho enemy phức tạp)
 │   ├─ AGameModeBase              luật chơi của map hiện tại (chỉ tồn tại trong world)
 │   ├─ AGameStateBase             trạng thái của trận/màn (timer màn, đã qua checkpoint…)
 │   ├─ APlayerState               xu, điểm của người chơi trong màn
 │   ├─ AHUD                       vẽ UI
 │   └─ các actor gameplay khác    APlantEnemy, AItemBlock, ACoin, ALevelExit, …
 ├─ UActorComponent                logic gắn vào actor, có TickComponent
 │   ├─ USceneComponent            có vị trí tương đối, attach vào parent
 │   │   ├─ UBoxComponent          collision AABB, channel/response, OnHit/OnBeginOverlap
 │   │   ├─ USpriteComponent / UFlipbookComponent   render
 │   │   └─ UCameraComponent
 │   └─ UMovementComponent
 │       └─ UPlatformerMovementComponent   gravity, walk/run/jump, ground check (≈ UCharacterMovementComponent)
 ├─ UWorld                         sở hữu actors, FTimerManager, FCollisionSystem, subsystems, GameMode
 ├─ ULevel                         dữ liệu map: tile layers, collision tiles, danh sách spawn
 ├─ UGameInstance                  sống suốt game: mạng, màn đã qua, save/load
 ├─ UWorldSubsystem / UGameInstanceSubsystem
 └─ asset: UTexture, USprite, UFlipbook
```

### 2.2 Lifecycle

```
UGameEngine::Run
  └─ mỗi frame (fixed 60Hz):
       UWorld::Tick(dt)
         1. Input  → APlayerController::ProcessInput → gọi action đã bind
         2. FTimerManager::Tick(dt)
         3. Tick actor theo tick group: PrePhysics → (movement + collision) → PostPhysics
         4. Dispatch OnComponentHit / OnComponentBeginOverlap / EndOverlap
         5. Xoá actor đã Destroy() (pending kill) cuối frame → EndPlay
       UWorld::Render → camera → tile layers → actors theo layer → AHUD::DrawHUD
```

- `AActor::BeginPlay()` gọi khi actor được spawn vào world (sau khi component đã đăng ký).
- `AActor::Destroy()` chỉ đánh dấu; world xoá thật cuối frame → hết lỗi con trỏ treo giữa frame.
- Tham chiếu chéo giữa actor dùng `TWeakObjectPtr<T>` (đơn giản: handle + check `IsValid`), ví dụ actor mà player đang cầm.

### 2.3 Spawn

```cpp
AWalkerEnemy* E = GetWorld()->SpawnActor<AWalkerEnemy>(Location);
GetWorld()->SpawnActor(TSubclassOf<AActor>(PowerUpClass), Location);   // theo class lấy từ data
```
- `TSubclassOf<T>` = class được đăng ký trong `FActorClassRegistry` theo tên (`"WalkerEnemy"`). Level loader và `AItemBlock` (nội dung khai báo bằng tên class) đều spawn qua registry này.

### 2.4 Collision (giống Unreal)

- `ECollisionChannel`: `WorldStatic`, `WorldDynamic`, `Pawn`, `Enemy`, `Pickup`, `Projectile`, `Trigger`.
- `ECollisionResponse`: `Ignore`, `Overlap`, `Block` cho từng channel; đặt preset ở `UBoxComponent` (`"BlockAll"`, `"OverlapPawnOnly"`, `"Pickup"`…).
- `Block` → movement dừng lại + `OnComponentHit(FHitResult)`. `Overlap` → `OnComponentBeginOverlap` / `EndOverlap`.
- Platform một chiều: flag `bOneWay` trên component/tile, chỉ block từ trên xuống.
- Thay `IsBlocking`, `IsCollidable`, `IsCollidableInside`, `IsDirectionColliable` hiện tại.
- Query: `UWorld::SweepSingle`, `OverlapBox`, `LineTrace` (dùng cho dò mép vực của enemy, thay `CCheckFall`).

### 2.5 Damage & tương tác

```cpp
struct FDamageEvent { EDamageType Type; /* Stomp, Tail, Shell, Fire, Bump, Lava */ FVector2D Direction; };

virtual float AActor::TakeDamage(float Amount, const FDamageEvent&, AController* Instigator, AActor* DamageCauser);
UGameplayStatics::ApplyDamage(Target, Amount, Event, Instigator, Causer);
```
- Mỗi actor tự quyết phản ứng trong `TakeDamage` (Shell enemy bị dẫm → chui vào mai, bị đuôi quất → lật ngửa).
- Interface cho phần không phải sát thương: `IInteractable` (pickup), `IBumpable` (khối bị đội từ dưới / bị mai đâm), `IHoldable` (mai có thể cầm), `IStompable` (trả về có cho dẫm không + độ nảy).
- Kết quả: `APlayerCharacter` không còn `dynamic_cast` theo từng loại object.

### 2.6 Delegates & Timer

- `TDelegate<Sig>`, `TMulticastDelegate<Sig>` (bind lambda hoặc member, `Broadcast`, `RemoveAll(this)`).
- Ví dụ: `OnComponentHit`, `OnBeginOverlap`, `APlayerState::OnCoinsChanged`, `AGameModeBase::OnPlayerDied`.
- `FTimerManager` trong `UWorld`: `SetTimer(FTimerHandle&, Callback, Seconds, bLoop)`, `ClearTimer`, `IsTimerActive`. Dừng theo pause của world. Thay toàn bộ `GetTickCount64()` + 7 timer trong Mario.

### 2.7 Input (kiểu Enhanced Input)

- `UInputAction` (`IA_Move`, `IA_Jump`, `IA_Run`, `IA_Crouch`, `IA_Pause`, `IA_Confirm`…).
- `UInputMappingContext` ánh xạ phím DirectInput / XInput → action; có thể có context riêng cho gameplay / menu / world map.
- `APlayerController::SetupInputComponent()` bind: `Input->BindAction(IA_Jump, ETriggerEvent::Started, this, &APlatformerPlayerController::OnJumpStarted)`.
- Controller chuyển lệnh cho Pawn đang possess (`APlayerCharacter::Jump()`, `StopJumping()`, `Move(float)`), giống Unreal.

### 2.8 GameMode / State / Instance — ai giữ cái gì

| Class | Sống bao lâu | Giữ gì / làm gì |
|---|---|---|
| `UPlatformerGameInstance` | Cả game | Mạng, màn đã qua, item kho, save/load, chuyển map (`OpenLevel`) |
| `APlatformerGameMode` | 1 map màn chơi | Luật: spawn player, xử lý player chết (trừ mạng, restart / về world map), qua màn, power-up theo form |
| `AWorldMapGameMode` | Map world map | Di chuyển giữa các node, vào màn |
| `ATitleGameMode` | Map tiêu đề | Menu bắt đầu |
| `APlatformerGameState` | 1 map | Đồng hồ đếm ngược, trạng thái màn (playing / cleared / game over) |
| `APlatformerPlayerState` | 1 map (copy từ/về GameInstance khi đổi map) | Xu, điểm, form hiện tại |
| `APlatformerHUD` | 1 map | Vẽ thanh trạng thái, P-meter, menu game over, đọc từ PlayerState/GameState qua delegate |

GameMode được chọn theo map (khai báo trong file map hoặc file `DefaultGame.ini`), thay cho `if (id == SCENE_X)` hiện tại.

---

## 3. Bảng ánh xạ code cũ → mới

| Hiện tại | Mới |
|---|---|
| `CGame` | `UGameEngine` (window, D3D, loop) + `UGameInstance` (chuyển map) |
| `CScene` / `CPlayScene` | `UWorld` + `ULevel`; luật theo map → các `AGameModeBase` |
| `CGameObject` | `AActor` + components |
| `CMario` | `APlayerCharacter : ACharacter` + `APlatformerPlayerController` + `UPlatformerMovementComponent` + `UPowerForm*` |
| `CSampleKeyHandler`, `CKeyEventHandler` | `UInputMappingContext` + `UEnhancedInputComponent` trong controller |
| `CGoomba` | `AWalkerEnemy` (+ `UWingComponent` cho biến thể có cánh) |
| `CKoopas` | `AShellEnemy` (`IStompable`, `IHoldable`) |
| `CCheckFall` | xoá, dùng `UWorld::LineTrace` |
| `CPiranhaPlant` / `CFireBall` | `APlantEnemy` / `AFireball` |
| `CHitBox` (đuôi) | `UBoxComponent` gắn vào player, bật khi tấn công, gây `FDamageEvent{Tail}` |
| `CLuckyBox` | `AItemBlock` (`IBumpable`, nội dung = `TSubclassOf<APickupBase>` từ map) |
| `CBrick` (gold) / `CHiddenButton` | `ABreakableBlock` / `ASwitchBlock` |
| `CCoin`, `CMushroom`, `CSuperLeaf` | `ACoin`, `APowerUpPickup` (kiểu form cấp ra là data) |
| `CRandomGadget` / `CPortal` | `ALevelGoal` / `ALevelExit` |
| `CTeleport` | `AWarpVolume` (đích = actor/điểm khai báo trong map) |
| `CGround`, `CPlatform` | tile collision trong `ULevel` (không còn là actor) |
| `CEffects` + `CObjectPool` | `AEffectActor` + `UEffectSubsystem : UWorldSubsystem` (pool theo world) |
| `CDataManager` | `UPlatformerGameInstance` + `APlatformerPlayerState` |
| `CPlayer` (HUD), `COverGameMenu` | `APlatformerHUD` (+ widget đơn giản `UUserWidget`) |
| `CIntroScene`, `CPath` | `AWorldMapNode` actors + `AWorldMapGameMode` + `AWorldMapPawn` |
| `CCollision` | `FCollisionSystem` trong `UWorld` |
| `Grid` | `FSpatialHash` trong `FCollisionSystem` |
| `CTextures`, `CSprites`, `CAnimations` | `UAssetManager` quản lý `UTexture`, `USprite`, `UFlipbook` |

---

## 4. Các phase

### Phase 0 — Lưới an toàn
Mục tiêu: build được bằng CLI; dọn bug trước khi đụng kiến trúc.

- [ ] Build CLI: `msbuild SuperMario.sln /p:Configuration=Debug` (xác nhận platform trong `.vcxproj`), ghi vào README.
- [ ] Sửa bug:
  - [ ] `CLuckyBox::GetIsCollected()` đổi state (getter có side effect).
  - [ ] `CKoopas::GetBoundingBox`: `else if (PARAKOOPAS_STATE_FLY_LEFT)` luôn true.
  - [ ] `CHitBox::OnCollisionWithKoopas` so `state` của hitbox thay vì của koopas.
  - [ ] Parakoopa đáp đất bên phải gọi `FLY_RIGHT` thay vì `WALKING_RIGHT`.
  - [ ] Chuyển scene sau khi chết phụ thuộc `KeyState` gọi `SetState` mỗi frame.
  - [ ] So sánh float `abs(vx) == MARIO_RUNNING_SPEED`.
  - [ ] `heldKoopas` có thể dangling khi koopas bị xoá.
  - [ ] `CPlayScene::Update` bỏ `objects[0]` vì giả định là Mario.
  - [ ] `RenderMap` có thể đọc ngoài mảng ở cột cuối.
- [ ] Phím debug (`1/2/3/0/U/P/T/I`) bọc trong `#ifdef _DEBUG`.

**Xong khi:** build sạch từ CLI, chơi hết màn 1 như trước.

### Phase 1 — Engine core
- [ ] Tạo cây thư mục `Source/Engine`, `Source/Game`, `Content`; chuyển file cũ vào `Source/Game/Legacy` (chỉ di chuyển, chưa sửa).
- [ ] Core: `FVector2D`, `FBox2D`, `TDelegate`, `TMulticastDelegate`, `TWeakObjectPtr`, `UE_LOG`-style `LOG(Category, Verbosity, ...)`.
- [ ] `UObject` (tên, outer, `GetWorld()`), `AActor`, `UActorComponent`, `USceneComponent`.
- [ ] `UWorld`: danh sách actor (`unique_ptr`), `SpawnActor<T>`, destroy cuối frame, tick group, `FTimerManager`, pause.
- [ ] `UGameEngine`: main loop fixed timestep 60Hz (accumulator, clamp dt).
- [ ] **Cầu nối legacy:** `ALegacyActor : AActor` bọc một `CGameObject` → toàn bộ object cũ chạy trong `UWorld` mới mà không phải sửa. `CPlayScene` trở thành người nạp map vào `UWorld`.

**Xong khi:** game chạy y như cũ nhưng loop/tick/xoá actor đi qua `UWorld`.

### Phase 2 — Components, collision, input
- [ ] `UBoxComponent` + `FCollisionSystem`: channel/response, swept AABB (port từ `CCollision`), `OnComponentHit`, overlap begin/end, `SweepSingle`, `LineTrace`.
- [ ] `USpriteComponent`, `UFlipbookComponent` (flip theo hướng → bỏ animation `_LEFT`).
- [ ] `UAssetManager` + `UTexture` / `USprite` / `UFlipbook` (bọc `CTextures/CSprites/CAnimations`).
- [ ] `UMovementComponent`, `UPlatformerMovementComponent` (gravity, walk/run accel/decel, jump, `IsMovingOnGround()`, `EMovementMode::Walking / Falling / Flying`), thông số đọc từ `Content/Config/Movement.ini`.
- [ ] Enhanced Input: `UInputAction`, `UInputMappingContext`, `UEnhancedInputComponent`.
- [ ] `APawn`, `ACharacter`, `AController`, `APlayerController`.

**Xong khi:** có thể dựng một `ACharacter` test đi/nhảy trên tile collision bằng hệ thống mới, song song với Mario cũ.

### Phase 3 — Player
- [ ] `APlayerCharacter : ACharacter` + `APlatformerPlayerController`.
- [ ] State machine gameplay (`EPlayerAction`: Idle, Walk, Run, Skid, Jump, Fall, Crouch, Kick, Hold, Attack, Fly, Transform, Dead, AutoWalk, Pipe) — chuyển state ở một chỗ, xoá cờ `isSitting / isAttack / isKick / isFly / allowFly / aniFly / inTransform / transformSmallToBig / autoMoving`.
- [ ] `UPowerForm` (strategy, `U` vì không phải actor): `USmallForm`, `UBigForm`, `UTailForm` — cung cấp kích thước box, bộ flipbook, `CanAttack()`, `CanFly()`, `GetFormOnDamaged()`.
- [ ] P-meter trong `UPlatformerMovementComponent` (chạy đủ lâu → được bay).
- [ ] Tấn công đuôi = `UBoxComponent` con, bật bằng timer, gây `FDamageEvent{Tail}`.
- [ ] Chết → `AGameModeBase::OnPlayerDied` broadcast; GameMode quyết định restart / về world map.
- [ ] Xoá `CMario` và `CSampleKeyHandler`.

**Xong khi:** chơi được đầy đủ như cũ (đi, chạy, nhảy, ngồi, đá/cầm mai, quất đuôi, bay, biến hình, chết); `PlayerCharacter.cpp` < ~400 dòng.

### Phase 4 — Actors gameplay
- [ ] `FDamageEvent`, `AActor::TakeDamage`, `UGameplayStatics::ApplyDamage`; interfaces `IStompable`, `IBumpable`, `IHoldable`, `IInteractable`.
- [ ] Enemy: `AEnemyBase`, `AWalkerEnemy` (+ `UWingComponent`), `AShellEnemy`, `APlantEnemy`, `AFireball`.
- [ ] Block: `ABlockBase`, `AItemBlock`, `ABreakableBlock`, `ASwitchBlock`.
- [ ] Pickup: `APickupBase`, `ACoin`, `APowerUpPickup`.
- [ ] World: `ALevelGoal`, `ALevelExit`, `AWarpVolume`, `AKillVolume`, `ACameraBoundsVolume`.
- [ ] Effects: `AEffectActor` + `UEffectSubsystem`.
- [ ] Xoá class `C*` tương ứng sau khi thay thế.

**Xong khi:** `grep dynamic_cast Source/Game` ≈ 0; thêm enemy mới không cần sửa player.

### Phase 5 — World theo dữ liệu
- [ ] Map → Tiled (`.tmj`): tool Python convert từ `scene_1_map.txt` + `scene_1_objects.txt`.
  - Layer `Background` / `Foreground`: tile vẽ.
  - Layer `Collision`: tile `Solid` / `OneWay` (thay `switch` sprite ID).
  - Layer `Actors`: object có `class` = tên actor đã đăng ký + custom properties.
  - Layer `Volumes`: `ACameraBoundsVolume`, `AKillVolume`, `AWarpVolume`, `ALevelExit`.
  - Map property `GameMode` = tên class GameMode.
- [ ] `ULevel` + level loader (nlohmann/json, vendored).
- [ ] `FActorClassRegistry` + macro `REGISTER_ACTOR_CLASS(AWalkerEnemy)`.
- [ ] `UCameraComponent` + logic follow, clamp theo `ACameraBoundsVolume` (thay `2495/255/2048/416`).
- [ ] `FSpatialHash` cho broadphase; tick/render theo vùng camera + margin.
- [ ] Các GameMode: `APlatformerGameMode`, `AWorldMapGameMode`, `ATitleGameMode`; `UGameInstance::OpenLevel(Name)`.
- [ ] Xoá `CPlayScene`, `CScene`, `Define.h` scene IDs, `AssetIDs.h` object types.

**Xong khi:** thêm màn mới = 1 file `.tmj`, không sửa C++.

### Phase 6 — Hoàn thiện
- [ ] `UPlatformerGameInstance`: mạng, màn đã qua, save/load (`Saved/SaveGame.json`).
- [ ] `APlatformerPlayerState`, `APlatformerGameState`, `APlatformerHUD` (delegate thay polling).
- [ ] Pause / game over dạng widget overlay.
- [ ] Âm thanh: `UAudioSubsystem` (XAudio2), phát theo event.
- [ ] Options: rebinding qua `UInputMappingContext`, tay cầm XInput.
- [ ] Transition (fade) thành phần của `UGameInstance::OpenLevel`.

---

## 5. Cách làm việc

1. Phase 0 → 6 theo thứ tự; mỗi phase branch `refactor/phase-N-<tên>`.
2. Commit nhỏ, build CLI + chơi thử màn 1 trước khi merge.
3. Class cũ chỉ xoá khi class mới đã thay thế hoàn toàn.
4. Unit test (Microsoft Native Unit Test) cho phần engine thuần: `FBox2D`, sweep AABB, `FTimerManager`, delegates.

## 6. Rủi ro

- **Fixed timestep đổi cảm giác điều khiển** — hằng số hiện tính theo `dt` biến thiên; cần chỉnh lại sau Phase 1.
- **Lớp cầu nối legacy** làm Phase 1–3 có hai hệ thống song song; giữ nó mỏng và xoá ngay khi xong Phase 4.
- **Bám Unreal quá mức** dễ over-engineering: chỉ thêm khái niệm khi có chỗ dùng thật (vd. `AAIController` là tuỳ chọn).
- **Convert map sang Tiled** tốn công nhất; làm bằng tool, không vẽ lại tay.
