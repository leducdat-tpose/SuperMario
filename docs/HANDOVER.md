# Handover — refactor SuperMario theo kiến trúc Unreal

File này dành cho agent tiếp quản. Đọc hết trước khi sửa code. Kế hoạch đầy đủ ở [REFACTOR_PLAN.md](REFACTOR_PLAN.md); file này nói **đang ở đâu, làm thế nào, và làm gì tiếp**.

Cập nhật: 2026-12-28, HEAD `ff26e61` trên branch làm việc `refactor/phase-3` (chưa push; `master` / `origin/master` ở `c4cf9a8`).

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
- Trạng thái cuối đã kiểm: Debug 27/27 và Release `--twice` 27/27 tại `ff26e61`.

### Đọc golden sau khi chuyển một class

State log mỗi frame: `%08d id Type x y vx vy state enable deleted`, sắp theo id; `Type` là tên class bỏ prefix C/A (`ACoin` → `Coin`), nên chuyển class không đổi tên trong log.

- `o=` là hash thứ tự update của danh sách object cũ; `h=` là hash chuỗi nên đổi theo `o=`. Khi một class rời danh sách cũ, **chỉ `o=`/`h=` được phép đổi**.
- Cách kiểm: viết script nhỏ bỏ các trường ` o=` và ` h=` rồi so phần còn lại với golden. Giống hệt → `run_tests.py --update`, rồi `--config Release --twice` phải 27/27.
- Mọi lần chuyển class tới giờ đều giữ golden (trừ `o=`/`h=`); thay đổi hành vi duy nhất có chủ ý là `world_probe` (actor spawn giữa bước tick ngay trong bước đó).

## 4. Kiến trúc hiện tại (cầu nối legacy ↔ actor)

Thư mục:

- `SuperMario/Source/Engine/` — `Core` (MathTypes, Delegate, Log, DebugIds, GameClock, Coverage), `GameFramework` (Object, Actor, ActorComponent, SceneComponent), `Components` (BoxComponent, PlatformerMovementComponent), `Physics` (FCollisionSystem — port 1:1 của CCollision), `World` (UWorld, FTimerManager), `Engine` (UGameEngine), `Launch/main.cpp`, `Tests`.
- `SuperMario/Source/Game/` — `Actors` (ABoxMoverActor), `Enemies`, `Items`, `Level`, `Player` (AHitBox), `Bridge` (proxy legacy), `Automation`, `Legacy` (code cũ còn lại), `Tests`.

Đã chuyển sang actor (golden giữ nguyên): `ACoin`, `AMushroom`, `ASuperLeaf`, `AGoomba`, `AKoopas`, `APiranhaPlant`, `AFireBall`, `ACheckFall`, `AHitBox`, `AGround`, `APlatform`, `ALuckyBox`, `ABrick`, `AHiddenButton`, `APortal`, `ATeleport`, `ARandomGadget`, `AMario`.

Còn trong `Legacy/`: `CEffects` + `CObjectPool`, `COverGameMenu`, `CPlayer` (HUD), `CIntroScene` + entity, `CPlayScene`, `CGame`, `CCollision`, `CDataManager`, `CSampleKeyHandler`, sprite/texture/animation/tilemap.

Cơ chế quan trọng (đọc kỹ trước khi đụng `CPlayScene::Update`):

- **Order key** (`FDebugIds`): actor `2*id`; object cũ `2*Last()+1` lúc vào danh sách (`PushObject`). `AActor::SetOrderKey` ghi đè (Koopa và nút ẩn đặt key sau checkfall của chúng; actor tĩnh của map đặt key ở `AddStaticObjects`). Khi trùng key, **actor đi trước** (`<=`). Sắp xếp dùng `OrderLess` (key rồi debug id).
- **Một vòng update xen kẽ:** `UpdateActorProxies` → `BuildCollisionTargets(coObjects)` → `RebuildLegacyColliders` → `world->BeginStep` (FlushPending, timer) → duyệt object cũ và actor theo key (object cũ có quy tắc bỏ HUD và vùng 300 px; actor qua `world->TickActor`) → `EndStep`. `bInUpdateLoop` chặn `Unload` giữa vòng. Actor vào world giữa bước tick ngay trong bước đó nhưng chỉ làm mục tiêu va chạm từ bước sau.
- **Bridge:** `CActorProxy` — mỗi box của actor có một proxy `CGameObject` sống cùng actor, đọc live box/vận tốc/xoá/state, chuyển tiếp vai trò bằng `dynamic_cast`. `FLegacyCollider` / `FLegacySource` cho chiều ngược lại. `Bridge/RoleLookup.h`: `FindRole<T>(const ICollider*)`, `IsBoxOf<TActor>`.
- **`UBoxComponent`:** mặc định làm tròn như code cũ (`Min = C - (int)W/2`); cờ `bLegacyIntegerHalf`, `bUseMinOffset` (platform), `bSymmetric` (portal), `bOneWayTop`; `BlockingQuery` (std::function, blocking tính live); `Velocity`; `bCollisionEnabled`.
- **`ABoxMoverActor`:** base cho actor di chuyển một box: `Velocity()`, `IntegrateVelocity`, `MoveAndCollide` (GatherColliders + FCollisionSystem::Process), `bCanScan`, `OnNoCollision`. Subclass viết lại `Update` cũ trong `Tick`, gần như nguyên văn.
- **Interface gameplay** (`Legacy/GameplayInterfaces.h`): `IStompable`, `IPressable`, `IPickup`, `IBumpable`, `IHarmful`, `ITrigger` với chữ ký `(IPlayer* Player, const FHitInfo& Hit)`; `IDamageable` nhận `FDamageEvent` theo giá trị; `IHoldable`. Mỗi object chỉ được một vai trò mà Mario xử lý (bản Debug kiểm).
- **Truy cập player:** code gameplay dùng `CPlayScene::GetPlayerFacade()` / `GetCurrentPlayer()` (trả `IPlayer*`); chỉ phím, HUD, automation, state log, camera dùng `CPlayScene::GetMario()` (`AMario*`).

## 5. Mario đã chuyển (`AMario` thay `CMario`, commit `ff26e61`)

- `Source/Game/Player/Mario.{h,cpp}`: `AMario : ABoxMoverActor, IPlayer`. Không giữ x/y/vx/vy riêng như kế hoạch cũ: vị trí ở root, vận tốc ở `Box->Velocity`, gia tốc ở `Accel` (giống các actor khác), nên proxy, state log, `place`/`teleport` luôn đọc giá trị live, không cần đồng bộ.
- `UpdateBoxSize()` (gọi cuối `SetState`, `SetLevel`, `StartTransform`, khi hết transform): cỡ box big/ngồi/nhỏ và `bCollisionEnabled = !bInTransform`. Blocking qua `BlockingQuery`; `CanScan` = còn sống và không transform; `bAlwaysTick`.
- Bỏ cờ `enable` của `CMario` (không chỗ nào tắt nó).
- `CPlayScene::player` là `AMario*` (world sở hữu), spawn ở loader đúng chỗ `CMario` được tạo; `GetPlayer()` đã xoá, dùng `GetMario()` / `GetPlayerFacade()`.
- Kiểm: 26 state log giống golden trừ `o=`/`h=`; Debug 27/27, Release `--twice` 27/27; 48/49 ảnh chụp giống từng pixel với bản `44306eb`, ảnh còn lại chỉ khác số `OBJ` của overlay debug (đếm danh sách object cũ, 14 → 13).

## 6. Việc tiếp theo (sau Mario)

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
