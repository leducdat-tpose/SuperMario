# SuperMario
<p align="center">Đồ án môn học Nhập môn phát triển Game - Trường Đại học Công nghệ thông tin - DHQG HCM.</p>
<p align="center">Code này mình đạt 8đ, các bạn thấy hay và hữu ích nhớ tặng mình 1 Star nha.</p>

### GIẢNG VIÊN HƯỚNG DẪN:
- Đinh Nguyễn Anh Dũng

### SINH VIÊN THỰC HIỆN:
Lê Đức Đạt - MSSV: 22520213 - Lớp: SE102.O21

### THƯ VIỆN HỖ TRỢ
- Directx 10 SDK

### MÔI TRƯỜNG PHÁT TRIỂN
- Microsoft Visual Studio 2022
- C++
- Mappy TiledMap Editor
- Paint.net

### TÀI LIỆU THAM KHẢO
- Đồ án Castlevania: https://github.com/catrom/Castlevania
- Resource: https://www.spriters-resource.com/nes/supermariobros3/
- Mappy: https://tilemap.co.uk/mappy.php
- Framework của thầy Đinh Nguyễn Anh Dũng: https://github.com/dungdna2000/gamedev-intro-tutorials

### BUILD (CLI)
Yêu cầu: Visual Studio 2022 (MSBuild), Windows 10 1703 trở lên.

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" SuperMario.sln -t:restore -p:RestorePackagesConfig=true
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" SuperMario.sln -p:Configuration=Debug -p:Platform=x64
```

Chạy game với thư mục làm việc là `SuperMario/` (asset được load theo đường dẫn tương đối).

### AUTOMATION
Game có thể chạy bằng script, ở chế độ nền, không dùng bàn phím thật:

```powershell
cd SuperMario
..\x64\Debug\SuperMario.exe --script ..\Tools\Automation\smoke_title.txt
```

- Mỗi frame dùng dt cố định 16 ms, nên cùng một script luôn cho cùng kết quả.
- Lệnh: `wait`, `press`, `release`, `hold`, `shot`, `state`, `objects`, `teleport`, `quit` (xem `SuperMario/AutomationDriver.h`).
- Ảnh chụp và log nằm trong `Saved/Automation/` (không commit).
- Script có sẵn trong `Tools/Automation/`: `smoke_title`, `tail_attack`, `camera_fall`, `reload_level`, `pause`.

Phím debug (chỉ bản Debug): `1/2/3` đổi dạng, `0` chết, `U` phòng bí mật, `I` bounding box, `O` overlay, `P` về world map, `T` log vị trí.
