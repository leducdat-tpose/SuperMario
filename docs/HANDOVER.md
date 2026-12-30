# Handover — refactor SuperMario theo kiến trúc Unreal

File này dành cho agent tiếp quản. Đọc hết trước khi sửa code. Kế hoạch đầy đủ ở [REFACTOR_PLAN.md](REFACTOR_PLAN.md); file này nói **đang ở đâu, làm thế nào, và làm gì tiếp**.

Cập nhật: 2026-12-29, branch làm việc `refactor/phase-3` (`origin/master` ở `31379e1`; phần âm thanh và fade chưa push).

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
- `run_tests.py`: selftest engine (137 check) + 26 script (record → replay) so với `Tools/Automation/golden/*.state`; fail nếu log có `[ERROR]`. Mặc định chạy nền (`--hidden`). Tuỳ chọn: `--update`, `--config Release --twice`, `--verbose`, `--show`. Debug mất ~95 s.
- **Không build lại trong lúc test đang chạy nền** (thay exe giữa chừng → kết quả sai).
- Trạng thái cuối đã kiểm: Debug 27/27, selftest 137 check (Phase 7). Release `--twice` kiểm lần cuối tại `bd56a6e`.
- **Quyết định khi tách `CDataManager` (để người dùng duyệt):**
  1. Xu, điểm, mạng, thẻ, world và màn đã qua nằm ở `UPlatformerGameInstance` (`Game/Gameplay/PlatformerGameInstance.*`), không ở game state. Lý do: tất cả đều mang từ màn này sang màn khác như game cũ; bảng ở §2.8 đặt xu/điểm vào `APlatformerGameState`, nhưng làm vậy sẽ mất chúng khi đổi màn.
  2. `APlatformerGameState` (`Game/Level/PlatformerGameState.*`, base `AGameStateBase`, không debug id, world không tick) chỉ giữ đồng hồ của màn, chuyển từ HUD sang. `ULevel::Update` gọi `UpdateClock` ngay trước `UpdateHud`, nên thứ tự trong bước không đổi. `UWorld::GetGameState()` / `SetGameState`.
  3. `UGameInstance::Get()` trả về `UPlatformerGameInstance` (lớp con, một instance; constructor của `UGameInstance` là protected), giống `GameInstanceClass` của Unreal nhưng cố định trong code.
  4. `ATitleGameMode::CountsLevelTime()` = false. Màn tiêu đề không có HUD nên trước đây đồng hồ không chạy; giờ đồng hồ thuộc game state (có ở mọi màn), nên phải tắt rõ ràng.
  5. Bỏ `time` / `UpdatePlayTime` / `SaveData` (chỉ ghi, không ai đọc) và `startInit` / `Unload` (không ai gọi). `IsLevelFinished` không còn chèn khoá như `operator[]` cũ; save chỉ ghi màn có `true` nên file không đổi.
  6. Macro `GADGET_*` / `DEFAULT_LIFE` … chuyển sang `PlatformerGameInstance.h`, giữ tên. Đổi sang enum để sau.
- **Kiểm tra màn chơi** (`Tools/LevelCheck/level_check.py`, chi tiết ở docstring của file):
  - `python Tools/LevelCheck/level_check.py SuperMario/scene01.txt --verify`: tìm đường tới đích bằng mô hình di chuyển (port từ `APlayerCharacter` + `FCollisionSystem`), quét mọi chỗ đứng tới được, rồi chạy đường đó trong game bằng automation (lệnh `clearenemies`, không có kẻ địch) và đọc statelog.
  - Kết quả và ảnh ở `Saved/LevelCheck/<scene>.txt` / `.png`. Màn 1 (dạng nhỏ): đường đi 853 frame, PASS trong game; xu trên trời (cần bay) và phòng bí mật (cần ngồi vào ống) không tới được, đúng như mong đợi.
  - `--calibrate`: so mô hình với log của `run_tests.py` (chạy test trước): 98,8% bước khớp tới 0,01 px; phần lệch là pause, tự đi sau đích, frame đầu màn.
  - Chưa mô hình: kẻ địch, power-up, đuôi (bay), ngồi / ống, platform di chuyển. Mô hình dùng double, game dùng float: lệch ~0,01 px sau vài trăm bước, nên đường đi luôn phải được kiểm bằng `--verify`.
  - Chấm đạt bằng tín hiệu của game: script có `expect_coverage Mario.RandomGadget`, và không được chết hay đổi dạng trước đó. Đường đi bị cắt ngắn thì báo FAIL (đã thử).
  - Còn mở (theo review): mô hình dùng double; nếu một màn mới hay fail ở `--verify` vì đường đi sát mép thì giả lập float32, hoặc thử đường đi kế tiếp.
  - `HiddenButton` và `Teleport` không phải khối rắn (nút chỉ hiện khi gạch mở ra; ống là trigger không chặn). Lưu ý: role `platform-end-oneway` trong `tileset_1.collision` tạo platform **rắn** (`APlatform::Init(..., bInHard)`), ngược với comment trong file đó; công cụ làm theo code.
- **Màn 2 "Canyon Run"** (`SuperMario/scene02.txt` + `scene02_map.txt`, tên `Level2`, scene id 4): bố cục tự thiết kế, không lấy từ map gốc; dùng tileset 1 và kẻ địch có sẵn. **Nguồn là `Tools/LevelDesign/build_level2.py`** (độ cao địa hình theo cột, ống, khối, đối tượng); hai file màn được sinh ra từ đó, sửa script rồi chạy lại, đừng sửa tay.
  - Quyết định: đỉnh địa hình là một platform rắn (89/90/91), hai cạnh bên là tile `ground` (93/95) để bậc cao thành tường thật, ruột (94) chỉ để trang trí; script báo lỗi nếu một đỉnh chỉ rộng 1 ô. Cuối màn có tường khối xanh và một `Portal` như màn 1: sau đích Mario tự đi phải vào portal để về bản đồ thế giới (thiếu portal thì Mario kẹt ở tường). Hoa ăn thịt được ghi trước `StaticGeometry` (như màn 1) để tile ống có order key sau và che hoa khi hoa thụt xuống. `Portal X Y R B`: game lấy X,Y làm **tâm**, kích thước (R-X, B-Y). Mây trang trí dùng tile 26/27 (tile 24 là `ground`, rắn), đặt ở hàng 14–15 vì camera chỉ thấy từ hàng 14 trở xuống.
  - Bản đồ thế giới: nút 2 (Level1) nối phải sang nút 3 (126,20) rồi nút 4 (158,20) mở `Level2`, ô "2" trên hình. Chưa khoá theo việc xong màn 1 (game hiện không có cơ chế khoá).
  - Kiểm tra: `level_check.py SuperMario/scene02.txt --verify` PASS (đường 983 frame, 26/26 xu tới được, mọi hộp của màn đánh được). Test hồi quy `Tools/Automation/level2_run.txt` là đường đi đó + về bản đồ (`expect_coverage Mario.Portal`); đổi màn thì sinh lại bằng công cụ kiểm tra rồi `run_tests.py level2_run --update`.
  - Công cụ kiểm tra giờ tự tìm đường trên bản đồ thế giới tới màn cần kiểm (BFS trên `[PATHOVERWORLD]` của `sceneintro.txt`), không còn cố định cho màn 1.
  - Chưa kiểm: chơi có kẻ địch (công cụ xoá kẻ địch); vị trí kẻ địch đặt ở chỗ rộng, nên người chơi thử bằng tay.
- **Kẻ địch riêng của game** (`Source/Game/Enemies/Hopper|Spiker|Buzzer`), hình tự vẽ (`Tools/Art/draw_enemies2.py` vẽ từ bảng ký tự → `textures/enemies2.png`, texture id 50, và `Content/Source/Characters/<Tên>.anim.json`; rồi `python Tools/Animation/anim.py build`). Không dùng art bên ngoài.
  - `Hopper X Y`: đứng chờ 900ms, nhảy về phía người chơi khi người chơi cách dưới 176px; dẫm thì bẹp. `Spiker X Y dir`: bò chậm, quay đầu ở tường **và ở mép đất** (nhìn trước chân bằng `FCollisionSystem::AnyBlockingOverlap`, hàm mới của engine, có selftest); dẫm thì bị gai (mất dạng); nó bò vào người chơi cũng gây đau, chỉ đuôi / mai rùa trượt mới hạ được. `Buzzer X Y range dir`: bay qua lại hình sóng, xuyên địa hình; đường bay là hàm của thời gian từ lúc spawn (không trôi); dẫm, đuôi hay mai đều hạ được.
  - Quyết định: hình bị hạ (KnockedOut) là bản lộn ngược vẽ sẵn trong texture, vì renderer không lật sprite; Spiker có bản đi trái / phải. Kẻ địch (cũ và mới) chỉ chạy khi gần khung hình; Buzzer khi bắt đầu chạy sẽ nhảy tới đúng chỗ trên đường bay của nó (ở ngoài màn hình nên không thấy).
  - Màn 2 có 2 con mỗi loại. Test `enemies_new.txt` (sinh bởi `Tools/Automation/make_enemies_new.py`): Spiker quay ở tường / mép, dẫm Hopper, Hopper nhảy rồi đánh trúng, gai Spiker, dẫm Buzzer, Buzzer đâm vào, đuôi hạ Spiker. Hộp người chơi chặn kẻ địch nhưng không phải mặt đất với Hopper / Spiker (đáp lên đầu người chơi = gây đau, không "cưỡi"). Kẻ địch rơi xuống vực không bị xoá (như Goomba). Chưa test: mai rùa hạ kẻ địch mới, chạm cạnh Spiker. Chưa ai chơi thử màn 2 có kẻ địch bằng tay.
- **Cờ dòng lệnh của Phase 7** (chạy automation mặc định tắt hết, để test không phụ thuộc máy): `--save-game <file>`, `--input-ini <file>`, `--sound`, `--fade`, `--overlay` (lớp tối khi pause / game over); chơi thường: `--mute`. Chơi thường (không script, không `--record` / `--statelog`) mới đọc `Saved/SaveGame.json` và `Content/Config/Input.ini`.

### Đọc golden

State log mỗi frame: `%08d id Type x y vx vy state enable deleted`, sắp theo id; `Type` là tên class bỏ prefix C/A (`ACoin` → `Coin`; HUD là `Hud`). `o=` hiện là hằng số (hash của danh sách object cũ, nay rỗng); `h=` là hash chuỗi.

- Thay đổi chỉ là refactor → golden phải giống **từng byte** (chạy `run_tests.py` không `--update`).
- Thay đổi có chủ ý tên/hash → so bản `--verbose` (`--statelog-full`, có từng entry) trước/sau, bỏ hash, rồi mới `--update`. Ảnh: so ảnh chụp automation từng pixel với bản trước (build HEAD cũ trong `git worktree` nếu cần).

## 4. Kiến trúc hiện tại

Mọi object của scene là actor trong `UWorld` của `CPlayScene`; không còn `CGameObject`, `CCollision`, proxy hay danh sách object cũ (commit `ff989b9`).

Thư mục:

- `SuperMario/Source/Engine/` — `Core` (MathTypes, Delegate, Log, DebugIds, GameClock, Coverage), `GameFramework` (Object, Actor, ActorComponent, SceneComponent), `Components` (BoxComponent, PlatformerMovementComponent), `Physics` (FCollisionSystem), `World` (UWorld, FTimerManager), `Engine` (UGameEngine), `Launch/main.cpp`, `Tests`.
- `SuperMario/Source/Game/` — `Actors` (AGameplayActor + AEnemyBase / APickupBase / ABlockBase, RoleLookup, GameplayStatics, BoundingBoxDraw), `Gameplay` (GameplayInterfaces, PlayerTypes, FItemFactory), `Render` (sprite/texture/animation/tilemap D3D10), `Assets` (UAssetManager, UFlipbook, UFlipbookComponent), `Enemies`, `Items`, `Level`, `Player` (AMario, AHitBox), `Effects` (AEffects, FEffectPool), `UI` (AHud, AOverGameMenu), `WorldMap` (AIntroScene, AIntroSceneEntity, CPath), `Automation`, `Legacy`.
- Không còn `CGame` / `CPlayScene` / `CScene`: `FRenderer` (D3D, vẽ, camera, font, bbox) và `FInputSystem` (bàn phím, giao phím cho player controller của level hiện tại) ở `Game/Render`; `UGameInstance` (file game, bảng level, chuyển màn, pause, game over) ở `Game/Gameplay`; `ULevel` (một level: world, tile map, `[LEVEL]`, game mode, loader) ở `Game/Level/Level.*`. `UWorld::bOrderByKey` + `StepInOrder` / `RenderInOrder` lo thứ tự update / va chạm / vẽ. Còn trong `Legacy/`: `Define.h` / `AssetIDs.h`, `Utils`, `debug`.

Cơ chế quan trọng:

- **Order key** (`FDebugIds`): actor `2*id`; `AActor::SetOrderKey` ghi đè bằng `ListOrderKeyNow()` (= `2*Last()+1`) ở những chỗ code cũ thêm object vào danh sách muộn hơn lúc tạo: Koopa và nút ẩn (sau checkfall), actor tĩnh của map (`AddStaticObjects`), mũi tên của menu game over (tick đầu của menu). `OrderLess` (key rồi id) quyết định thứ tự update, mục tiêu va chạm và vẽ.
- **Vòng update** (`CPlayScene::Update`): `BeginStep` → actor đã begin play sắp theo key → lặp `EnterPendingSpawns` + `TickActor` (actor spawn giữa bước tick trong bước đó, nhưng chỉ làm mục tiêu va chạm từ bước sau) → `EndStep` → `AHud::UpdateHud` (cả khi pause) → camera. Bộ lọc tick 300 px quanh Mario (`SetTickFilter`; Mario `bAlwaysTick`).
- **Vẽ:** actor layer < `Effects` theo key; layer ≥ `Effects` (debug) theo layer; HUD cuối cùng. `AEffects` cố ý ở layer `Player` để vẽ theo key như code cũ.
- **`UBoxComponent`:** làm tròn như code cũ (`Min = C - (int)W/2`); `bLegacyIntegerHalf`, `bUseMinOffset`, `bSymmetric`, `bOneWayTop`, `BlockingQuery`, `Velocity`, `bCollisionEnabled`.
- **`ABoxMoverActor`:** `Velocity()`, `Accel`, `IntegrateVelocity`, `MoveAndCollide`, `bCanScan`, `OnNoCollision`.
- **Interface gameplay** (`Gameplay/GameplayInterfaces.h`): `IStompable`, `IPressable`, `IPickup`, `IBumpable`, `IHarmful`, `ITrigger` `(IPlayer*, const FHitInfo&)`; `IDamageable` + `FDamageEvent`; `IHoldable`. `FindRole<T>(ICollider*)` (`Actors/RoleLookup.h`).
- **Player:** `APlayerCharacter : ACharacter` (`ACharacter = TBoxMover<APawn>`, `Engine/GameFramework/Pawn.h`, `BoxMover.h`). Vị trí ở root, vận tốc ở box, gia tốc `Accel`. Dạng sức mạnh: `UPowerForm` (`USmallForm`, `UBigForm`, `UTailForm`, `Player/PowerForms.*`) quyết định box, animation, ngồi, cầm mai, đuôi (quất + bay), dạng sau khi bị đánh; số `Level` vẫn là state (log, script, HUD). Bay: `UPlayerFlightComponent`. Chết: `APlatformerGameMode::HandlePlayerDeath` (`UWorld::GetAuthGameMode`), mode không có debug id. Actor hạ tầng (controller, game mode) có id 0: `AActor::IsGameplayObject()` false, state log / automation / overlay bỏ qua. `SetLevel` với level lạ giờ báo lỗi và không làm gì (trước đây dịch y rồi không vẽ gì). Gameplay dùng `CPlayScene::GetPlayerFacade()` / `GetCurrentPlayer()` (`IPlayer*`); phím, HUD, automation, state log, camera dùng `GetPlayerCharacter()`.
- **File scene** (`SuperMario/scene*.txt`, tách bằng tab): `[GAMEMODE]` (đầu file: `PlatformerGameMode` / `WorldMapGameMode` / `TitleGameMode`, quyết định điều khiển, player, đếm giờ), `[ASSETS]` (thư mục `Content/Flipbooks/<Tên>`), `[TILEMAP]` (cột 9: bảng va chạm `Content/Maps/*.collision`), `[LEVEL]` (camera, `killY`), `[PATHOVERWORLD]`, `[OBJECTS]` (`TênClass x y [cột thêm]`, đăng ký ở `CPlayScene::GetObjectClasses`). `killY` giờ chỉ có ở màn 1 (trước đây `y > 624` áp cho mọi scene; player ở bản đồ / tiêu đề không có trọng lực nên không khác). Chuyển màn bằng tên: `UGameInstance::Get().OpenLevel("WorldMap")` (`Game/Gameplay/GameInstance.*`); tên lấy từ cột 3 của `[SCENES]` trong `mario-sample.txt` (`start Title`). Dòng `[GAMEMODE]` có cột 2 là màn tiếp theo (`GetNextLevel` / `OpenNextLevel`: chết / qua màn → `WorldMap`, Start ở tiêu đề → `WorldMap`, game over "End" → `Title`); nút đường đi trên bản đồ ghi tên màn (`-` nếu không có). Id số vẫn là danh tính của màn trong log và trong bản ghi màn đã qua; hằng `SCENE_*` đã xoá. Thêm một màn: file scene + một dòng `[SCENES]` + một nút đường đi, không sửa C++. Khác biệt có chủ ý: chết trên bản đồ (chỉ automation làm được) giờ đi tới màn tiếp theo của bản đồ (`Title`) thay vì `WorldMap`. Bản ghi màn đã qua (`UPlatformerGameInstance`) theo id số: đổi thứ tự `[SCENES]` thì tiến độ đi theo id, không theo tên (cần nhớ khi làm save game). `scene00.txt` (file cũ, asset đã xoá) đã bỏ.
- **Effect:** `FEffectPool::Get().Play(x, y, type, point, ...)` (12 effect xoay vòng, tạo sau khi load scene).
- **Input:** `FInputMap` (phím → tên action), `UInputComponent`, `AController` / `APlayerController` (`Engine/Input`, `Engine/GameFramework/Controller.*`). `APlatformerPlayerController` (`Game/Player`) thay `CSampleKeyHandler`; `CPlayerInputRouter` trong `PlayScene.cpp` chuyển phím từ `CGame` sang controller. Controller không có debug id (`AActor(ENoDebugId)`), state log bỏ qua id 0.
- **Animation:** nguồn `SuperMario/Content/Source/Characters/<Tên>.anim.json` (sửa file này) → `python Tools/Animation/anim.py build` → `Content/Flipbooks/<Tên>/`. `UAssetManager` nạp theo `[ASSETS]` của scene; actor có `UFlipbookComponent` (`SetCharacter("Goomba")`, `Play("Walking")`). Playback dùng chung theo flipbook như `CAnimation` cũ. Sprite vẽ thẳng (HUD, tile, map) vẫn dùng `CSprites` theo `ID_SPRITE_*`. Không còn code nào vẽ animation theo id: `UAssetManager` vẫn đăng ký flipbook vào `CAnimations` theo legacy id, nhưng chỉ để `CAnimations` sở hữu và giải phóng `CAnimation`; khi bỏ `CAnimations` thì để `UFlipbook` sở hữu animation và xoá `legacyId`. `anim.py build` báo lỗi khi hai nhân vật trùng sprite id hoặc legacy id. `anim.py slice` để cắt frame của sheet mới; `check --legacy-rev 11ec53e` chứng minh dữ liệu không đổi.

## 5. Đã xong gần đây

`ff26e61` AMario · `3058a0a` AEffects/FEffectPool · `b472a91` world map + menu game over · `d5eacbc` AHud · `ff989b9` xoá cầu nối legacy (golden giống từng byte) · `11ec53e` input/controller · `eb4623d` pipeline animation · `a3b0459` `UFlipbookComponent`, bỏ 122 macro `ID_ANI_*` · Phase 4: `b6bbab9` `APawn`/`ACharacter`/`APlayerCharacter` (log đổi tên `Mario` → `PlayerCharacter`) · `3d03ecc` `UPowerForm` · `0c82627` `UPlayerFlightComponent` · `457669d` GameMode xử lý chết · Phase 5: `0add7d6` `Cast<T>`, `ApplyDamage` · `9512d82` base class actor · `0850baa` dọn `Legacy/` · Phase 6: `897e0ab` bảng va chạm tile · `bde0e0a` `[OBJECTS]` theo tên class · `f75493c` `[LEVEL]` + đích của ống · `2a2174f` `[GAMEMODE]` · `9e32d64` `OpenLevel` · `d632d35` world theo order key · `fa76a2f` tách `CGame` · `bd56a6e` `ULevel`, bỏ `CScene` · `a43f965` sửa bàn phím không nhận handle cửa sổ sau khi tách `CGame` · Phase 7: `9d05265` save game · `1320489` `Input.ini` · `a5b4138` XInput · `e1d9265` HUD qua delegate · `e3604ac` / `31379e1` sửa theo review (hành động nhiều phím, tay cầm khi DirectInput hỏng, ghi save an toàn) · `7ecff27` / `5c47e1e` âm thanh XAudio2 · `1e353e1` fade-in · overlay pause / game over (HUD vẽ lớp tối rồi biển PAUSE hoặc menu game over; `AOverGameMenu::DrawMenu`, mũi tên `SetDrawnByOwner`). Mọi bước: golden giống từng byte, ảnh giống từng pixel.

## 6. Việc tiếp theo

0. Màn và kẻ địch mới của riêng game (người dùng duyệt ngày 2026-12-29; không dựa trên bố cục màn của game gốc): xong công cụ kiểm tra màn (`Tools/LevelCheck`) màn 2 "Canyon Run" (test `level2_run`) và 3 kẻ địch mới Hopper / Spiker / Buzzer (test `enemies_new`). Tiếp: tuỳ chọn bộ sinh màn đi qua cùng bộ kiểm tra. Mở rộng mô hình: dạng lớn + ngồi vào ống, đuôi.
0. Phase 7 xong. Người dùng cần thử bằng tay: bàn phím thật, tay cầm thật, nghe âm thanh (agent không làm được).
1. Phần nhỏ còn lại của Phase 3: `USpriteComponent` cho sprite vẽ thẳng (cần đặt tên sprite trong `Sprites.json`); render queue theo `ERenderLayer` (đổi thứ tự vẽ → đổi hình có chủ ý); thông số movement đọc từ `Content/Config/Movement.ini`.
2. Phase 6 — còn lại: `AWorldMapNode` thay `CPath`; bước 2 tuỳ chọn (Tiled).
3. Phase 5 — còn lại: volume (`AKillVolume` thay `y > 624`, `ACameraBoundsVolume` thay số cứng của camera) làm cùng Phase 6; `UWingComponent` (cánh của paragoomba / parakoopa); không đổi tên class sang tên chung (chỉ làm đổi tên log).
4. Phase 4 — phần còn lại (đã làm: pawn/character, power form, flight, game mode; golden giống từng byte):
   - **Không** gộp cờ thành một enum `EPlayerAction`: kick / attack / ngồi / transform / chết / bay chồng lên nhau (ngồi khi đang biến hình hoặc chết, đá khi đang chạy…), một enum sẽ đổi hành vi. Nếu muốn làm, đó là thay đổi hành vi có chủ ý: cần so log có sai số (±1 px, sự kiện giống hệt) và ghi lại golden.
   - `PlayerCharacter.cpp` ~490 dòng (mục tiêu plan < 400): có thể tách tiếp transform, cầm mai, timer kick/attack.
   - Đuôi vẫn là actor `AHitBox` (plan: component). Đổi sang component sẽ bỏ id của hitbox → mọi id sau đó lệch → cần so log có ánh xạ id.
   - Trước đây là ghi chú cũ của Phase 4: (player state machine, `UPowerForm`), Phase 5–7 theo plan.
3. Khi hết việc refactor: người dùng muốn subagent review game còn thiếu gì rồi thêm tính năng. **Không** dựng lại nội dung của game gốc (màn, nhân vật, hình, cơ chế đặc trưng); chỉ review như một platformer 2D nói chung và thêm tính năng gốc (đã nói với người dùng ngày 2026-12-28).
4. Cập nhật REFACTOR_PLAN §9 sau mỗi nhóm việc.

## 7. Bẫy đã gặp

- Thiếu include trực tiếp: header từng nhận `GameplayInterfaces.h` / `Define.h` gián tiếp qua header của class cũ; khi xoá class cũ thì phải thêm include trực tiếp.
- Lambda giữ member → capture `this`.
- Script automation nhạy với vị trí/thời gian (`wait`, `place`); khi một script không còn đi qua nhánh cần thiết thì `expect_coverage` báo — chỉnh script chứ đừng xoá kiểm tra.
- Check `IsBoxOf` trong một số actor là code chết (box không blocking) — giữ để giống code cũ, không phải bug.
- Lá (`ASuperLeaf`) cố ý giữ bug cũ: chạm đất thì chìm qua sàn (có coverage `SuperLeaf.Landed`).
- `UGameInstance::Load` mở màn đầu tiên ngay lập tức: thứ gì màn cần (save, `Input.ini`) phải nạp trước nó.
- Handler của action có thể gửi thêm sự kiện phím (bỏ pause phát lại các lần nhả phím): không giữ iterator qua lúc dispatch.
- Text của D3DX font được gom tới `End()` của sprite batch: vẽ gì đè lên text thì phải `Flush()` trước.
- `sed -i` trong Git Bash có thể bỏ CR của file CRLF: sửa file bằng Python (`newline=''`).
