# Handover — refactor SuperMario theo kiến trúc Unreal

File này dành cho agent tiếp quản. Đọc hết trước khi sửa code. Kế hoạch đầy đủ ở [REFACTOR_PLAN.md](REFACTOR_PLAN.md); file này nói **đang ở đâu, làm thế nào, và làm gì tiếp**.

Cập nhật: 2026-12-28, HEAD `c4cf9a8` (đã có trên `master` và `origin/master`; branch làm việc `refactor/phase-3`).

---

## 1. Bối cảnh

- Đồ án SE102 cũ (C++, DirectX 10 qua NuGet `d3dx10`, VS2022, chỉ x64). Repo học tập, không phát hành.
- Mục tiêu: biến code đồ án thành "game thật" với kiến trúc giống Unreal Engine: `UObject` / `AActor` / `UActorComponent` / `UWorld`, prefix U/A/F/E/I/T/b, PascalCase, tên file không có prefix, tách `Source/Engine` và `Source/Game`.
- Người dùng muốn trả lời bằng **tiếng Việt**, và muốn **lên kế hoạch / giải thích trước khi sửa lớn**.

## 2. Quy tắc làm việc (người dùng đã yêu cầu)

1. **Mỗi bước nhỏ:** build → chạy test hồi quy → commit (commit message tiếng Anh, ngắn, kiểu `AGoomba replaces CGoomba`).
2. **Không push** khi người dùng chưa yêu cầu. Khi được bảo push lên main: fast-forward `master` tới branch làm việc rồi `git push origin master`.
3. **Review đối kháng:** sau mỗi nhóm thay đổi, nhờ session Claude Desktop tên `sm-reviewer` (cùng thư mục, chỉ đọc) review. Gửi bằng `SendMessage` tới `sm-reviewer`; trả lời về dạng cross-session message. Tin "idle" không phải yêu cầu. Nếu agent của bạn không có kênh này thì bỏ qua bước này và báo người dùng.
4. **Thay đổi ảnh hưởng hình ảnh** → chụp màn hình bằng chính game (lệnh `shot` của automation), không dùng tool chụp cửa sổ.
5. **Input** luôn inject bên trong game (automation), không điều khiển bàn phím thật.
6. Làm liên tục theo plan, phase này sang phase khác, không cần dừng hỏi giữa các phase — trừ bước lớn rủi ro (như chuyển Mario, xem §6) thì nói kế hoạch trước.

## 3. Build và test

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" SuperMario.sln -p:Configuration=Debug -p:Platform=x64 -v:m -nologo -m
python Tools\Automation\run_tests.py
```

- Game chạy với thư mục làm việc `SuperMario/`.
- **Thêm / xoá file .cpp/.h** → chạy `python Tools/Project/sync_project.py` để đồng bộ `.vcxproj` (giữ nguyên `/w14263` trong AdditionalOptions — cảnh báo hàm che hàm virtual, rất hữu ích khi port).
- `run_tests.py`: selftest engine (98 check) + 27 script (record → replay) so với `Tools/Automation/golden/*.state`; fail nếu log có `[ERROR]`. Mặc định chạy nền (`--hidden`). Tuỳ chọn: `--update`, `--config Release --twice`, `--verbose`, `--show`. Debug mất ~95 s.
- **Không build lại trong lúc test đang chạy nền** (thay exe giữa chừng → kết quả sai).
- Trạng thái cuối đã kiểm: Debug 27/27 tại `c4cf9a8`. Release `--twice` 27/27 kiểm lần cuối tại `31bc4ff`; nên chạy lại một lần trước khi bắt đầu bước mới.

### Đọc golden sau khi chuyển một class

State log mỗi frame: `%08d id Type x y vx vy state enable deleted`, sắp theo id; `Type` là tên class bỏ prefix C/A (`ACoin` → `Coin`), nên chuyển class không đổi tên trong log.

- `o=` là hash thứ tự update của danh sách object cũ; `h=` là hash chuỗi nên đổi theo `o=`. Khi một class rời danh sách cũ, **chỉ `o=`/`h=` được phép đổi**.
- Cách kiểm: viết script nhỏ bỏ các trường ` o=` và ` h=` rồi so phần còn lại với golden. Giống hệt → `run_tests.py --update`, rồi `--config Release --twice` phải 27/27.
- Mọi lần chuyển class tới giờ đều giữ golden (trừ `o=`/`h=`); thay đổi hành vi duy nhất có chủ ý là `world_probe` (actor spawn giữa bước tick ngay trong bước đó).

## 4. Kiến trúc hiện tại (cầu nối legacy ↔ actor)

Thư mục:

- `SuperMario/Source/Engine/` — `Core` (MathTypes, Delegate, Log, DebugIds, GameClock, Coverage), `GameFramework` (Object, Actor, ActorComponent, SceneComponent), `Components` (BoxComponent, PlatformerMovementComponent), `Physics` (FCollisionSystem — port 1:1 của CCollision), `World` (UWorld, FTimerManager), `Engine` (UGameEngine), `Launch/main.cpp`, `Tests`.
- `SuperMario/Source/Game/` — `Actors` (ABoxMoverActor), `Enemies`, `Items`, `Level`, `Player` (AHitBox), `Bridge` (proxy legacy), `Automation`, `Legacy` (code cũ còn lại), `Tests`.

Đã chuyển sang actor (golden giữ nguyên): `ACoin`, `AMushroom`, `ASuperLeaf`, `AGoomba`, `AKoopas`, `APiranhaPlant`, `AFireBall`, `ACheckFall`, `AHitBox`, `AGround`, `APlatform`, `ALuckyBox`, `ABrick`, `AHiddenButton`, `APortal`, `ATeleport`, `ARandomGadget`.

Còn trong `Legacy/`: **`CMario`**, `CEffects` + `CObjectPool`, `COverGameMenu`, `CPlayer` (HUD), `CIntroScene` + entity, `CPlayScene`, `CGame`, `CCollision`, `CDataManager`, `CSampleKeyHandler`, sprite/texture/animation/tilemap.

Cơ chế quan trọng (đọc kỹ trước khi đụng `CPlayScene::Update`):

- **Order key** (`FDebugIds`): actor `2*id`; object cũ `2*Last()+1` lúc vào danh sách (`PushObject`). `AActor::SetOrderKey` ghi đè (Koopa và nút ẩn đặt key sau checkfall của chúng; actor tĩnh của map đặt key ở `AddStaticObjects`). Khi trùng key, **actor đi trước** (`<=`). Sắp xếp dùng `OrderLess` (key rồi debug id).
- **Một vòng update xen kẽ:** `UpdateActorProxies` → `BuildCollisionTargets(coObjects)` → `RebuildLegacyColliders` → `world->BeginStep` (FlushPending, timer) → duyệt object cũ và actor theo key (object cũ có quy tắc bỏ HUD và vùng 300 px; actor qua `world->TickActor`) → `EndStep`. `bInUpdateLoop` chặn `Unload` giữa vòng. Actor vào world giữa bước tick ngay trong bước đó nhưng chỉ làm mục tiêu va chạm từ bước sau.
- **Bridge:** `CActorProxy` — mỗi box của actor có một proxy `CGameObject` sống cùng actor, đọc live box/vận tốc/xoá/state, chuyển tiếp vai trò bằng `dynamic_cast`. `FLegacyCollider` / `FLegacySource` cho chiều ngược lại. `Bridge/RoleLookup.h`: `FindRole<T>(const ICollider*)`, `IsBoxOf<TActor>`.
- **`UBoxComponent`:** mặc định làm tròn như code cũ (`Min = C - (int)W/2`); cờ `bLegacyIntegerHalf`, `bUseMinOffset` (platform), `bSymmetric` (portal), `bOneWayTop`; `BlockingQuery` (std::function, blocking tính live); `Velocity`; `bCollisionEnabled`.
- **`ABoxMoverActor`:** base cho actor di chuyển một box: `Velocity()`, `IntegrateVelocity`, `MoveAndCollide` (GatherColliders + FCollisionSystem::Process), `bCanScan`, `OnNoCollision`. Subclass viết lại `Update` cũ trong `Tick`, gần như nguyên văn.
- **Interface gameplay** (`Legacy/GameplayInterfaces.h`): `IStompable`, `IPressable`, `IPickup`, `IBumpable`, `IHarmful`, `ITrigger` với chữ ký `(IPlayer* Player, const FHitInfo& Hit)`; `IDamageable` nhận `FDamageEvent` theo giá trị; `IHoldable`. Mỗi object chỉ được một vai trò mà Mario xử lý (bản Debug kiểm).
- **Truy cập player:** code gameplay dùng `CPlayScene::GetPlayerFacade()` / `GetCurrentPlayer()` (trả `IPlayer*`); chỉ phím, HUD, automation, state log, camera dùng `CPlayScene::GetMario()` (`CMario*`). Commit `c4cf9a8` gom mọi chỗ về accessor này để bước chuyển Mario chỉ đổi một chỗ.

## 5. Việc tiếp theo: chuyển Mario (`AMario` thay `CMario`)

Đã chuẩn bị xong: `IPlayer` facade + `FHitInfo` (`712e2f0`), `PlayerTypes.h`, `AHitBox`, `UBoxComponent::BlockingQuery` (`48b5b03`), `CPlayScene::GetMario` (`c4cf9a8`). Người dùng **chưa xác nhận bắt đầu** — hỏi lại (hoặc trình bày kế hoạch dưới đây) trước khi làm.

Kế hoạch (theo review #28 của sm-reviewer):

1. Tạo `Source/Game/Player/Mario.{h,cpp}`: `AMario : ABoxMoverActor` (hoặc `AActor` + `ICollisionSource`), cài `IPlayer`. Tên `AMario`, **không** `APlayer` (HUD đã là `CPlayer`).
2. Port gần như nguyên văn `Legacy/Mario.cpp` (793 dòng): giữ x/y/vx/vy riêng và đồng bộ vào actor/box sau mỗi lần đổi, để box luôn đúng giá trị hiện tại.
3. Giữ chính xác:
   - Thứ tự trong `Update`: cổng enable → yêu cầu chuyển cảnh khi chết → nhánh transform (vx=vy=0; khi xong, nếu `transformSmallToBig == -1` thì `y += (24-12)/2`) → else tích phân, `MarioDecelerate`, kẹp, `CheckingNextToWall`, mai đang cầm, reset untouchable (start=0), kết thúc attack (tắt hitbox), kết thúc kick, `AllowToFly`, `Fly`, `isOnPlatform` theo `isFly`, `y > 624` → DIE → va chạm → `CancelKickWhenBraking`.
   - Giá trị khởi đầu timer: các `*_start` = -1, riêng `fly_cooldown_start` = 0.
   - Thứ tự `OnCollisionWith`: trigger trước; blocking ny (vy=0, cờ chạm đất) / nx (preX, isNextToWall, vx=0); rồi stompable / pressable / pickup / bumpable / harmful (dùng `FindRole`).
   - `IsCollidable = state != DIE`; blocking = `state != DIE && untouchable == 0` → `Box->BlockingQuery`; `CanScan = state != DIE && !inTransform`; box collision enabled = `!inTransform`.
   - Mục tiêu va chạm = đúng tập coObjects cũ (gồm cả HUD/effect/entity intro đang là object cũ).
   - Input trước update; `ay = 0` ở intro/title; `AddHitBox` khi lên RACCOON (kiểm order key của hitbox); chuyển scene hoãn như cũ.
   - `GetBoundingBox` big/sit/small với nửa nguyên; `SetLevel` dịch y + effect.
4. Đổi `CPlayScene::GetMario` và loader sang `AMario`; sửa `SampleKeyEventHandler`, `Player.h` (HUD), `AutomationDriver`, `StateLog`, đường đi world map trong `IntroScene`, camera.
5. Kiểm: golden chỉ khác `o=`/`h=`; Debug 27/27; Release `--twice` 27/27; chụp màn hình vài script (title, màn 1, raccoon) so với trước.
6. Commit, nhờ sm-reviewer review.

## 6. Sau Mario

1. Chuyển nốt `CEffects` (pool), `COverGameMenu`, `CPlayer` (HUD), `CIntroScene` + entity sang actor.
2. Xoá `coObjects` / `BuildCollisionTargets`, `CActorProxy`, `CCollision`, danh sách object cũ; chạy lại test parity.
3. Phần còn lại của Phase 3 (xem REFACTOR_PLAN §4):
   - `UAssetManager`, `USpriteComponent`, `UFlipbookComponent`, render queue theo `ERenderLayer`.
   - **Pipeline animation** (người dùng yêu cầu rõ): tool `Tools/Animation/` (Python + Pillow, có thể đóng gói .exe) với `slice` / `build` / `import-legacy`, xuất `Content/Flipbooks/<Nhân vật>/<Tên>.flipbook`, game gọi `Play("Walk")` theo tên thay id số. Kiểm bằng ảnh chụp automation giống từng pixel.
   - `FInputMap`, `UInputComponent`, `APawn`, `ACharacter`, `AController`, `APlayerController`.
4. Phase 4 (player state machine, `UPowerForm`), Phase 5–7 theo plan.
5. Cập nhật REFACTOR_PLAN §9 sau mỗi nhóm việc.

## 7. Bẫy đã gặp

- Thiếu include trực tiếp: header từng nhận `GameplayInterfaces.h` / `Define.h` gián tiếp qua header của class cũ; khi xoá class cũ thì phải thêm include trực tiếp.
- Lambda giữ member → capture `this`.
- Script automation nhạy với vị trí/thời gian (`wait`, `place`); khi một script không còn đi qua nhánh cần thiết thì `expect_coverage` báo — chỉnh script chứ đừng xoá kiểm tra.
- Check `IsBoxOf` trong một số actor là code chết (box không blocking) — giữ để giống code cũ, không phải bug.
- Lá (`ASuperLeaf`) cố ý giữ bug cũ: chạm đất thì chìm qua sàn (có coverage `SuperLeaf.Landed`).
