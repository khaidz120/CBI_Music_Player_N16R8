# Music ESP32-S3 — Music Player N16R8

Ghi chú firmware/thiết kế (v1.5.1) cho máy nghe nhạc ESP32-S3 N16R8 với màn hình
ST7789 1.9 inch, PCM5102A, microSD và 5 nút bấm vật lý. Khởi động vào **Watchface**
(mặt đồng hồ); từ đó `UP`/giữ `MENU` mở **Quick Shade**, `DOWN` mở **Thông báo**
iPhone, `RIGHT` mở Now Playing khi đang phát và `SELECT` mở **Home** gồm năm mục:
**Music** (thư viện thẻ SD), **Radio** (các kênh nghe nhanh), **YTMusic** (tìm
kiếm trực tuyến và phát stream), **Thông báo** (ANCS) và **Settings** (6 nhóm:
Wi-Fi, BLE (iPhone), Find My, Màn hình & lyric, Lưu trữ & thư viện, Giới thiệu).
Firmware tích hợp **iOS Companion** kiểu Apple Watch qua BLE: thông báo ANCS và
cuộc gọi đến, HID tìm iPhone, AMS tùy chọn, Bark Critical Alert, tìm máy ESP32,
chế độ ngủ/thức tiết kiệm pin và trang điều khiển Web UI offline nhúng trong
firmware.

## YTMusicServer 

Mã nguồn server YouTube Music chạy trên Termux/LAN/Cloudflare Tunnel nằm trong
[`ytmusicserver/`](ytmusicserver/) và được đóng gói cùng firmware trong repo này.
Xem hướng dẫn cài đặt, API phân trang/tìm kiếm theo danh mục, Web UI và cách
kết nối ESP32-S3 tại [`ytmusicserver/README.md`](ytmusicserver/README.md).

## Thay đổi từ v1.5.0 lên v1.5.1

- **Sửa lỗi nhạc YTMusic bị ngắt rồi phát lại sau ~10 phút (Remix / Thịnh hành):**
  - **YTMusicServer v1.4.4:** stream từ cache MP3 trả `Connection: close`, đóng kết nối sau khi hết file và **pacing theo bitrate** (burst đầu 48 KB rồi ~1x realtime cho User-Agent VLC/ESP32) để không làm đầy socket buffer của ESP32 gây zero-window/timeout. Chỉ ghi cache khi tiến trình `ffmpeg` kết thúc thành công (`returncode == 0`) và chưa bị hủy; ghi log `cached stopped` khi client ngắt giữa chừng.
  - **Firmware v1.5.1:** stream live không có `Content-Length` (close-delimited) không sinh `evt_eof` nên thư viện audio tự reconnect sau 10 giây và phát lại từ đầu. Firmware tự phát hiện gần hết bài (còn ≤6 giây và không tiến triển 4 giây) để chuyển bài kế tiếp; watchdog stream treo giảm còn **6 giây** sau khi đã phát (trước mốc reconnect 10 giây của thư viện), chờ khởi tạo ban đầu 30 giây để không cắt ngang lúc resolve/fallback 403.
- **Tài nguyên build v1.5.1:** Flash `59,6 %` (3.123.424 / 5.242.880 B), RAM tĩnh `~28,8 %` (94.312 / 327.680 B).
- Nâng `firmwareVersion` lên `1.5.1`; `ytmusicserver` lên `1.4.4`.

(Release v1.5.1: fix YTMusic stream stops and replay after ~10 minutes, pace cached MP3 stream, detect natural end for close-delimited streams)

## Thay đổi từ v1.4.4 lên v1.5.0

- **Khắc phục lỗi mất kết nối và tràn bộ nhớ khi đổi bài liên tục:**
  - Firmware áp dụng cơ chế Latest-Wins Coalescing kết hợp độ trễ xác nhận `220 ms` cho hàng đợi phát (`playbackQueue`), gom nhóm các thao tác chọn/chuyển bài nhanh thay vì dồn hàng loạt lệnh `stopSong()` / `connecttohost()` làm nghẽn vòng lặp chính.
  - Sửa logic dừng bài (`stopTrack()`), tránh xóa nhầm lệnh phát mới đang chờ xử lý; khi bài cũ kết thúc không tự chuyển bài ghi đè lựa chọn mới; tự động hủy các tác vụ nền cũ (lời bài hát, ảnh bìa, danh sách YTM) qua token định danh.
  - Bổ sung thông tin giám sát RAM tự do (Heap & PSRAM) vào `/api/state` và hiển thị trực tiếp trên Web UI.
- **Tối ưu hóa YTMusicServer (v1.4.3):**
  - Quản lý luồng theo Client IP (`_active_streams`): khi có yêu cầu `/stream` mới từ cùng một IP, tiến trình stream hoặc ffmpeg cũ sẽ tự động được hủy bỏ ngay lập tức, ngăn chặn tích tụ thread ngầm trên Termux.
  - Gửi HTTP header sớm ngay khi bắt đầu xử lý `/stream` (trước khi chờ resolve/ffmpeg chunk đầu tiên), giúp ESP32-S3 không bị timeout ở `readHeader()`.
  - Tự động dọn dẹp các tệp tạm `.part` mồ côi cũ hơn 15 phút khi khởi động và trong chu kỳ dọn cache; giới hạn cache MP3 tối đa ở mức 128 MB.
- **Tài nguyên build v1.5.0:** Flash `59,6 %` (3.122.874 / 5.242.880 B), RAM tĩnh `28,8 %` (94.312 / 327.680 B).
- Nâng `firmwareVersion` lên `1.5.0`; `ytmusicserver` lên `1.4.3`.

(Release v1.5.0: fix continuous track switching connection loss & memory leaks, optimize server stream cancel & cache)

## Thay đổi từ v1.4.3 lên v1.4.4

- **Sửa lỗi nhạc YTMusicServer bị ngắt giữa bài rồi phát lại từ đầu:**
  - Firmware đặt timeout kết nối audio (`audio.setConnectionTimeout(8000, 12000)`) thay cho mức mặc định 250 ms/2700 ms, tránh thư viện tự ngắt/reconnect khi mạng chậm.
  - Khi stream kết thúc sớm hoặc thư viện audio tự reconnect về `?t=0`, firmware phát tiếp từ vị trí đã nghe (`?t=<giây>`, lùi 1–2 giây) thay vì phát lại từ đầu; có watchdog phát hiện vị trí tụt về 0 hoặc stream đứng yên quá 15 giây (tối đa 4 lần thử mỗi bài).
  - `ytmusicserver` v1.4.2: `/stream/<id>.mp3` dùng chung cache MP3 với `/download` — nếu đã có file đầy đủ thì trả file tĩnh có `Content-Length`, `Accept-Ranges: bytes`, hỗ trợ HTTP `Range` và `?t=<giây>` (quy đổi sang byte offset theo frame MP3, trả `206 Partial Content` + `Content-Range`); nếu chưa có thì vẫn stream ffmpeg trực tiếp và ghi cache khi stream xong.
- **Thêm thanh tiến trình nhạc:**
  - TFT: thanh tiến trình ở màn Now Playing và Watchface hoạt động cho cả nhạc thẻ SD lẫn YTMusicServer (dùng thời lượng bài + vị trí phát, cộng offset khi resume `?t=`).
  - `/api/state` trả thêm `position`, `duration` (giây) và `progress` (0–1).
  - Web UI: thẻ “Đang phát” có thanh tiến trình và thời gian `đã phát / tổng thời lượng`, cập nhật mỗi lần poll trạng thái.
- **Sửa tab Remix báo không kết nối được:**
  - Bấm chip danh mục trong Web UI (cả Web UI nhúng firmware và Web UI của server) luôn xóa ô tìm kiếm cũ và tải feed của danh mục đó; tránh việc query cũ (ví dụ đang có chữ “remix”) bị ghép thêm hint thành tìm kiếm sai/chậm.
  - `ytmusicserver`: không ghép lặp hint danh mục (`remix remix` → `remix`) khi tìm kiếm trong tab.
  - Tăng timeout proxy `/api/ytm/feed|search` của ESP32 lên 20 s (kết nối 5 s, I/O 10 s) và Web UI `ytmApi` lên 24 s; phân biệt lỗi timeout với mất kết nối trong thông báo lỗi.
- **Tài nguyên build v1.4.4:** Flash `59,5 %` (3.118.958 / 5.242.880 B), RAM tĩnh `28,8 %` (94.296 / 327.680 B).
- Nâng `firmwareVersion` lên `1.4.4`; `ytmusicserver` lên `1.4.2`.

(Release v1.4.4: fix YTMusic stream restart, add progress bars, fix Remix tab)
## Thay đổi từ v1.4.2 lên v1.4.3

- **Sửa lỗi "Không kết nối được tới liên kết nguồn." khi Lưu vào thẻ SD từ YTMusicServer:**
  - `/download/<id>.mp3` của `ytmusicserver` phải giải mã nguồn YouTube và chuyển mã MP3 xong mới gửi header (thường 10–25 giây cho lần đầu). Firmware chỉ chờ header 6 giây ở bước kiểm tra nguồn (`probeSourceUrlJob`) và 15 giây ở bước tải (`runSaveDownloadJob`) nên báo lỗi kết nối.
  - Tăng thời gian chờ header khi kiểm tra nguồn lên `90 s` (tổng `100 s`), bước tải lên `90 s` (tổng `180 s`); Web UI chờ kết quả kiểm tra tới `150` lần poll.
  - `ytmusicserver` v1.4.1: thêm bộ đệm MP3 trên đĩa (`ytmusicserver_mp3_cache`, tối đa 256 MB) để lần kiểm tra/tải đầu tiên làm nóng bộ đệm, các lần sau trả header ngay lập tức; kiểm tra URL upstream thật sự phát được bằng Range probe trước khi trả cho client; thêm client `tv_embedded` và thử lại với URL mới khi googlevideo trả `403`; `/stream` cũng tự thử lại client khác thay vì thất bại ngay.
- **Tài nguyên build v1.4.3:** Flash `59,4 %` (3.114.870 / 5.242.880 B), RAM tĩnh `28,8 %` (94.288 / 327.680 B).
- Nâng `firmwareVersion` lên `1.4.3`.

(Release v1.4.3: fix save-to-SD probe timeout, cache YTMusicServer MP3 downloads)
## Thay đổi từ v1.4.1 lên v1.4.2

- **Sửa lỗi thẻ SD hiển thị/tải rất lâu và rớt kết nối Web UI khi quét lại:**
  - Thay các lần quét toàn bộ thẻ đồng bộ (`scanTracks`, `sdStatsWalk`, `sdSavedWalk`, `sdCollectFoldersRec`, duyệt tệp tạm) bằng một chỉ mục SD quét nền tăng dần (`SdIndexCache`, `processSdIndexScan()`) chạy trong `loop()`, mỗi lát khoảng 3000 µs dưới `sdLock`; chỉ mục dùng chung cho thư viện phát, thống kê dung lượng, **Nhạc đã lưu**, cây thư mục đích và danh sách tệp tạm.
  - Chỉ mục cũ vẫn phục vụ trong lúc quét; thao tác ghi/xóa/đổi tên/sao chép/upload/lưu tải/xóa tệp tạm đánh dấu chỉ mục bẩn kèm số thế hệ (`std::atomic`), hủy an toàn lượt quét cũ và quét lại từ đầu. Khi job tải/lưu đang chạy (`downloadBusy`) hoặc thẻ bị ngắt/gắn lại, lượt quét nhả khóa và hoãn lại.
  - `/api/sd/storage`, `/api/saved`, `/api/sd/folders` trả thêm `scanning`, `valid`, `truncated`; `POST /api/sd/rescan` trả `202` và xếp hàng; `POST /api/sd/clean_temp` trả `202` kèm `pending: true` khi chỉ mục chưa sẵn sàng.
  - Giảm ngân sách dò chi tiết trong `/api/sd/list` xuống khoảng 180 ms và tối đa 60 mục con/thư mục; bỏ phụ thuộc `libVer` để không quét lại thẻ ngoài ý muốn.
- **Sửa lỗi chức năng quản lý tệp trong Web UI không hoạt động:**
  - `openActionSheet()` dùng `dialogState.busy` khi `dialogState` có thể là `null`, ném `TypeError` trước khi gọi `onClick` của hành động (di chuyển, sao chép, xóa, đổi tên…). Thay bằng cờ riêng `actionSheetBusy`.
  - `cleanMgrTemp()` nhận đúng tham số `ctx` của hộp thoại; các danh sách tự làm mới khi quét nền xong, hộp chọn thư mục chờ chỉ mục sẵn sàng (`fetchSdFolders`), trạng thái quét hiển thị trên thẻ dung lượng và các drawer.
  - Đồng bộ lại nguồn Web UI rời dùng bước assemble `src/web_ui.h` (khớp hoàn toàn).
- **Tài liệu & phiên bản:** cập nhật `README.md` cho cơ chế chỉ mục SD nền; nâng `firmwareVersion` lên `1.4.2`.
- **Tài nguyên build v1.4.2:** Flash `59,4 %` (3.114.846 / 5.242.880 B), RAM tĩnh `28,8 %` (94.288 / 327.680 B).


## Thay đổi từ v1.4.0 lên v1.4.1

- **Loại bỏ đo pin ADC1 (GPIO1) và hiển thị `%` pin:**
  - Xoá chân `Pins::batterySense`, biến `batteryPercent`, `batteryVolts`, `lastBatterySample`, và các hàm `sampleBattery()`, `batteryWeak()`, `enforceBatteryPolicy()`.
  - Xoá khởi tạo ADC và chu kỳ đo pin 30 giây trong `setup()` / `loop()`.
  - Xoá `%` pin trên thanh trạng thái (`drawStatusBar`, đồng hồ dời sang `x = 6`), bỏ dòng `Pin ...%` ở `drawWatchface`, bỏ trạng thái `PIN YẾU` ở `drawQuickShade`.
  - Xoá các khoá `batteryPercent`, `batteryVolts`, `weakBattery` khỏi `/api/state` và gỡ chặn `caffeine` / `lyricAwake` theo mức pin yếu trên firmware và Web UI.
  - Gỡ hàm `IosCompanion::setBatteryLevel()`, giữ cố định mức `100` cho BLE HID.
- **Sửa lỗi boot loop `SPI bus already initialized` trên ESP32-S3:**
  - Đổi `FSPI` → `SPI2_HOST` (`1`) khi khởi tạo `Arduino_ESP32SPIDMA` trong `src/main.cpp` (trên ESP32-S3 Arduino core 3.x, `FSPI = 0` trùng `SPI1_HOST` của flash nội, gây `ESP_ERR_INVALID_STATE`).
- Nâng phiên bản firmware lên `1.4.1`.


## Thay đổi từ v1.3.0 lên v1.4.0

### iOS Companion kiểu Apple Watch (BLE HID + ANCS + AMS)
- Dùng chung **một stack NimBLE-Arduino 2.6.1** cho toàn bộ tính năng iPhone:
  BLE HID Consumer Control (Tìm iPhone), **ANCS** client (thông báo + cuộc gọi
  đến) và **AMS** (Apple Media Service, tùy chọn). Không dùng Bluetooth Classic.
- **BLE Companion** mặc định tắt (`bleEn=false`); bật/tắt từ Quick Shade, Cài
  đặt → BLE (iPhone) hoặc Web UI. Tắt BLE giải phóng stack và trả RAM; thông
  tin ghép nối (bond) vẫn được giữ để lần sau ghép lại nhanh. **Xóa ghép nối
  BLE** (`ble_reset_pair`) xóa toàn bộ bond và bộ đệm thông báo/cuộc gọi.
- Khi BLE đang tắt, **Tìm iPhone** qua BLE sẽ tự bật **on-demand 18 giây** (+1,8
  giây ân hạn nếu vừa kết nối), quảng bá để iPhone ghép lại rồi tự tắt và trả
  DRAM khi hết hạn.
- **ANCS** (mặc định bật, `ancsEn=true`): lưu tối đa **10 thông báo** trong ring
  buffer (mới nhất trước) gồm app, tiêu đề, nội dung, loại, thời gian, trạng
  thái chưa đọc; thông báo mới (không phải thông báo cũ có sẵn) tự **đánh thức
  màn hình** nếu đang ngủ, hiện **popup overlay 6 giây**; nhấn phím bất kỳ để
  đóng và trở lại đúng màn hình nền (giữ nguyên Lyrics). Có màn hình **Thông
  báo** xem danh sách/chi tiết; mở danh sách sẽ đánh dấu đã đọc.
- **Cuộc gọi đến ANCS**: overlay cuộc gọi với nút rõ ràng `LEFT` = **Từ chối**
  (ANCS Negative `0x01`), `RIGHT` = **Nghe** (ANCS Positive `0x00`), phím khác
  chỉ ẩn overlay (cuộc gọi vẫn còn trong danh sách Thông báo). Overlay ưu tiên
  dưới Find ESP32 và trên popup thông báo.
- **AMS** tùy chọn (mặc định tắt, `amsEn=false`) dùng chung liên kết BLE;
  **BLE media boost** (`bleBoost`) giảm connection interval để phản hồi nhanh
  hơn, đánh đổi thời lượng pin. Tìm iPhone chỉ gửi HID khi liên kết đã mã hóa
  **và** iPhone đã subscribe HID input report (chờ CCCD, không làm mất lệnh đang
  chờ), phát `Volume Up (0x00E9)` rồi `Play/Pause (0x00CD)`, mỗi phím giữ 55 ms.

### Màn hình kiểu Apple Watch, Quick Shade & Thông báo
- **Watchface**: giờ, ngày, pin, Wi-Fi/Offline, trạng thái BLE/ANCS, số thông
  báo chưa đọc, bài đang phát + dòng lyric hiện tại (nếu có) và tiến trình.
- **Quick Shade** (`UP`/giữ `MENU` từ Watchface) chỉ chứa 5 điều khiển nhanh:
  Độ sáng (20–100 %), Tắt tiếng, **Giữ màn hình** (Keep Screen On), **BLE
  Companion** (bật/tắt) và **Tìm iPhone**. `LEFT`/`MENU` quay lại Watchface.
- **Thông báo** (`DOWN` từ Watchface, hoặc Home → Thông báo): danh sách + chi
  tiết thông báo iPhone; cuộc gọi đến trong danh sách cũng mở được overlay.
- **Home** chỉ là điều hướng với 5 mục: Music, Radio, YTMusic, Thông báo, Cài
  đặt; `LEFT` quay về Watchface. **Settings** chia đúng **6 nhóm**: Wi-Fi,
  BLE (iPhone), Find My, Màn hình & lyric, Lưu trữ & thư viện, Giới thiệu.
  - BLE (iPhone): Xóa ghép nối, Thông báo ANCS, Dịch vụ AMS, Tăng tốc BLE.
  - Find My: Chế độ tìm iPhone (Auto/Bark Only/BLE Only), Bark Critical Alert,
    Chuông khi tìm máy.
  - Màn hình & lyric: Giao diện, Ảnh bìa, Hẹn giờ tắt màn (30/60/120/300/Tắt),
    Lyric thức (Lyric awake), Kiểu lyric (16 mục).
  - Không lặp lại các điều khiển đã có ở Quick Shade/Web UI (Wi-Fi, BLE tổng,
    Tìm iPhone, Giữ màn hình); chỉ một nguồn cấu hình duy nhất cho mỗi chức năng.

### Ngủ/thức, Keep Screen On, Screen Timeout & Lyrics
- **Hẹn giờ tắt màn hình** (`scrTimeout`, NVS uint16, mặc định **60 giây**): chỉ
  nhận `{0, 30, 60, 120, 300}`; `0` = tắt hẹn giờ, không bao giờ tự ngủ.
- **Giữ màn hình** (`caffeine`, Keep Screen On): chỉ nằm trong RAM, **luôn
  `false` sau khi khởi động lại**; bật/tắt bằng Quick Shade hoặc Web UI. Khi
  `caffeine=true`, timeout màn hình tạm hoãn.
- **Lyric awake** (`lyricAwake`, NVS bool, mặc định `false`): khi đang phát
  (không tạm dừng), đang hiển thị Lyrics và có lời (`lyricCount > 0`) thì
  timeout màn hình tạm hoãn.
- **Phím vật lý đầu tiên khi màn hình đang ngủ** chỉ gọi `wakeDisplay(true)` và
  bị **nuốt** (không điều hướng, không đổi âm lượng/pause). Thức dậy cập nhật
  `lastScreenInput`, giữ nguyên `showLyrics`/màn hình hiện tại, tính lại
  `lyricIndex` ngay, reset marquee/animation và vẽ lại; **không rời Lyrics khi
  vừa thức**.
- **Hai bộ đếm tách biệt**: `lastScreenInput` cho timeout màn hình và
  `lastLyricInput` cho **tự mở Lyrics sau 15 giây** không thao tác ở Now Playing.
  Tự mở Lyrics chỉ xảy ra khi màn hình thức, đang phát (không tạm dừng), bật
  lyric và không bị popup/cuộc gọi/Find che khuất.
- Auto-advance gọi `playTrack(next)` trực tiếp để **giữ `showLyrics`**; bài phát
  từ đường dẫn ngoài `tracks[]` (`currentTrackIndex >= trackCount`) được xử lý an
  toàn khi next/prev và khi vẽ ảnh bìa, không lặp `fillScreen()` thừa hay ghi đè
  thanh trạng thái/pin/đồng hồ.
- **Đèn nền**: độ sáng lưu luôn **≥ 5 %**; PWM = 0 **chỉ khi `displayAsleep`**.
  Find ESP32 nháy 100 % / 5 % khi đang thức (không bao giờ 0).

### Find My: Bark Critical Alert, Tìm iPhone & Tìm ESP32
- **Chế độ tìm iPhone** (`findMode`, NVS): `0` Auto (Bark nếu bật + có key +
  Wi-Fi đang kết nối, nếu không thì BLE), `1` Bark only, `2` BLE only.
- **Bark Critical Alert** (`barkEn=false` mặc định): máy chủ `barkSrv` (mặc định
  `https://api.day.app`), key `barkKey` lưu NVS. Gửi trong
  **`networkWorkerTask`** (`JOB_BARK`) nên không chặn phát nhạc; URL được mã hóa
  UTF-8 đầy đủ theo RFC 3986 (khoảng trắng → `%20`) và có tham số
  `?level=critical&volume=10&call=1`, ví dụ:
  `<barkSrv>/<barkKey>/T%C3%ACm%20iPhone/G%E1%BB%8Di%20t%E1%BB%AB%20m%C3%A1y%20nghe%20nh%E1%BA%A1c%20ESP32-S3?level=critical&volume=10&call=1`.
  Key **không bao giờ** trả về qua `/api/state`, không ghi log và bị xóa khỏi
  `webJobs[].arg1` ngay khi worker xong.
- **Tìm máy ESP32** (`find`): đánh thức màn hình, overlay đỏ/cam nháy đèn nền
  100 %/5 % (ưu tiên cao nhất, đè popup/cuộc gọi) trong 30 giây; phát **bíp nhẹ
  880 Hz** lặp mỗi 1,9 giây **chỉ khi** phát hiện tai nghe (GPIO48) **và**
  `findBeep=true`, âm lượng giới hạn `min(8, maxSafeVolume - 1)`; bất kỳ phím
  nào dừng, tự khôi phục âm lượng và xóa tệp tạm `/.cbi_findbeep.wav`.

### Web UI v1.4.0 (offline, inline)
- Trong thẻ **Màn hình & lyric**, ngay dưới **Hiện ảnh bìa** bổ sung: bật/tắt
  **Giữ màn hình luôn bật (Keep Screen On)**, chọn **Hẹn giờ tắt màn hình**
  (30/60/120/300/Tắt 0) và **Giữ màn hình khi đang hát lyric (Lyric awake)**.
- Thẻ **iPhone Companion (BLE)**: trạng thái (Tắt/Đang chờ ghép nối/Đang bảo
  mật/Đã kết nối/Tạm bật on-demand), bật/tắt BLE Companion, nút **Xóa ghép nối
  BLE** (có xác nhận), bật/tắt **ANCS** (kể cả cuộc gọi đến), bật/tắt **AMS**
  tùy chọn, trạng thái ANCS/AMS/số thông báo/cuộc gọi đến.
- Thẻ **Find My**: chọn chế độ Auto/Chỉ Bark/Chỉ BLE; bật/tắt Bark Critical
  Alert; ô máy chủ Bark; ô **Bark key dạng password** (chỉ nhập key mới để lưu,
  không bao giờ hiển thị lại); bật/tắt **Tăng tốc BLE media**, **Bíp nhẹ qua tai
  nghe khi tìm ESP32**; nút **Tìm iPhone** và **Tìm máy ESP32 (Find)**; hiển thị
  trạng thái Bark/HTTP gần nhất và màn hình ngủ.
- Toàn bộ CSS/JS/SVG vẫn inline trong `src/web_ui.h`, không CDN/font/JS ngoài.

### API, NVS & tài nguyên
- `/api/state` bổ sung các khóa ngắn: `bleEnabled`, `bleConnected`,
  `bleLinkReady`, `bleAdvertising`, `bleOnDemand`, `ancsEnabled`, `amsEnabled`,
  `bleAncsReady`, `bleAmsReady`, `findMode`, `bleMediaBoost`, `findBeep`,
  `barkEnabled`, `barkConfigured`, `barkServer`, `barkBusy`, `barkLastOk`,
  `barkLastHttp`, `caffeine`, `screenTimeout`, `lyricAwake`,
  `displayAsleep`, `notificationCount`, `unreadCount`, `incomingCall`,
  `incomingCaller`, `notifications` (mảng UID/app/tiêu đề/nội dung/loại/thời
  gian/chưa đọc/đang gọi). Không bao giờ trả `barkKey`.
- `/api/control` bổ sung các action mới (mọi nhánh thành công trả JSON
  `{"ok":true}`, lỗi trả JSON kèm HTTP 4xx/5xx): `ble`, `ble_reset_pair`, `ancs`,
  `ams`, `find_mode`, `bark`, `ble_media_boost`, `find_beep`, `caffeine`,
  `screen_timeout` (bắt buộc giá trị số nguyên không âm thuộc
  `{0,30,60,120,300}`, nếu sai trả HTTP 400 JSON), `lyric_awake`, `find_iphone`,
  `find`. Các action cũ (`play`, `toggle`, `next`, `previous`, `mute`, `theme`,
  `brightness`, `lyrics`, `offset`, `scale`, `url`, ...) giữ nguyên.
- Khóa NVS mới: `scrTimeout` (mặc định 60), `lyricAwake` (false), `bleEn`
  (false), `ancsEn` (true), `amsEn` (false), `findMode` (0), `barkEn` (false),
  `barkSrv` (`https://api.day.app`), `barkKey` (rỗng), `bleBoost` (false),
  `findBeep` (true); `caffeine` không lưu NVS.
- `platformio.ini` thêm `h2zero/NimBLE-Arduino@^2.3.0` (giải quyết bản 2.6.1);
  giữ nguyên cờ phần cứng, `partitions_16mb.csv` (2 slot OTA 5 MB, NVS 24 KiB,
  otadata 8 KiB, SPIFFS 6.160.384 B). Bản v1.4.0 build: Flash **59,4 %**
  (3.116.094 / 5.242.880 B mỗi slot app), RAM tĩnh **28,8 %** (94.256 / 327.680
  B), còn trống khoảng 2,03 MiB Flash app và 233 KiB RAM tĩnh.
- Nâng phiên bản firmware và YTMusicServer lên `1.4.0`.

## Thay đổi từ v1.2.0 lên v1.3.0

### Mở rộng tùy biến lyric 2D
- **TFT Settings → Display → Lyric settings** mở rộng thành 16 mục cuộn bằng
  Up/Down, Left/Right chỉnh giá trị, giữ Select quay lại.
- **Web UI → Màn hình & lyric** bổ sung đầy đủ các control tương ứng, đồng bộ
  qua `/api/state` và `/api/control`.
- Tùy chọn mới:
  - Phông chữ: Cơ bản / Mảnh / Đậm; Tỉ lệ chữ: 75% / 100% / 150%.
  - 8 màu chữ; Chế độ màu: Một màu / Cầu vồng từng dòng / Cầu vồng chuyển động.
  - Màu thứ hai (chuyển sắc): Tắt hoặc 8 màu, gradient ngang cho dòng đang hát.
  - Hiệu ứng xuất hiện: Mờ dần / Pop / Bay lên / Rơi xuống / Trượt.
  - Hiệu ứng biến mất: Mờ dần / Đi lên / Đi xuống / Thu nhỏ.
  - Chuyển động khi hiện: Đứng yên / Sóng / Nảy / Trôi nổi / Đung đưa.
  - Khoảng cách chữ & dòng: 80–140%; Giới hạn chữ mỗi dòng: 20–100 ký tự.
  - CHỮ IN HOA (hỗ trợ tiếng Việt có dấu), bố cục, chạy chữ dài, offset.
- **Loại bỏ các tùy chọn 3D không tương thích:** cỡ chữ 3D, khoảng cách 3D,
  bối cảnh thế giới 3D và tab/hiệu ứng 3D.
- Nâng phiên bản firmware và YTMusicServer lên `1.3.0`.

## Thay đổi từ v1.1.0 lên v1.2.0

### Đổi nguồn nhạc trực tuyến
- Chuyển nguồn nhạc trực tuyến sang **YTMusicServer** riêng, đóng gói trong
  [`ytmusicserver/`](ytmusicserver/): tự dò server trong LAN bằng UDP cổng 8766
  hoặc dùng URL Cloudflare, cấu hình dùng chung `ytmServer` giữa TFT và Web UI.
- YTMusicServer cung cấp feed/search theo 6 danh mục, phân trang, ảnh bìa JPEG,
  lời bài hát `.lrc`, stream và tải MP3.

### Tối ưu
- **TFT:** 10 bài/trang, chỉ giữ **3 trang (30 bài) trong RAM**; cuộn xuống cuối
  tự tải trang tiếp theo, cuộn lên đầu dùng lại trang cũ trong RAM; tự chuyển
  bài khi hết bài và tự phát lại bài đang phát nếu stream dừng giữa bài.
- **Web UI:** phân trang **Trang tiếp theo →** (20 bài/trang), tìm lại theo danh
  mục đang chọn khi còn từ khóa, tự chuyển bài khi stream kết thúc; poll
  `/api/state` mỗi 1,5 giây và chỉ tải lại `/api/tracks` khi thư viện thay đổi.
- **YTMusicServer:** chỉ tải đúng số bài cần cho từng trang, timeout
  `ytmusicapi` và tự fallback sang `yt-dlp`, ưu tiên IP LAN (`wlan`/`eth`) để
  tránh IP VPN/tun, cache kết quả tìm kiếm/ảnh bìa/lời.
- **Thẻ SD:** thao tác ghi/đọc được tuần tự hóa; lưu và sao chép qua tệp tạm
  `.part` rồi đổi tên; dọn tệp tạm và giải phóng bộ nhớ UI tốt hơn.

### Thêm
- **TFT YTMusic:** tự dò/kết nối lại server, bàn phím tìm kiếm và bàn phím
  **SERVER ADDRESS** (IP/Cloudflare), tự động phát tiếp, tải ảnh bìa
  `/cover/<id>.jpg?size=256` hiển thị ở Now Playing, lưu kèm `.jpg` và `.lrc`.
- **Web UI:** thẻ **Tìm nhạc trực tuyến** (YTMusicServer), **Lưu vào SD**,
  **Nhạc đã lưu** và **Quản lý SD**; giao diện offline trong `src/web_ui.h`.
- **API HTTP:** thêm 24 endpoint cho lưu SD (`/api/save/*`), nhạc đã lưu
  (`/api/saved`) và quản lý SD (`/api/sd/*`); `/api/state` bổ sung `ytmServer`,
  `ytmActive`, `ytmPublic`, `ytm`, `trackPath`, `sourceUrl`.
- **YTMusicServer v1.2.0:** Web UI có nút trang tiếp theo, tìm theo danh mục,
  tự chuyển bài/tự phát lại, kèm hướng dẫn đầy đủ tại
  [`ytmusicserver/README.md`](ytmusicserver/README.md).
- **Phiên bản & tài liệu:** firmware và server nâng lên `1.2.0`; README tiếng
  Việt đầy đủ.

## Sơ đồ GPIO

| Chức năng | GPIO | Ghi chú |
| --- | ---: | --- |
| TFT SCK / MOSI | 12 / 11 | FSPI / SPI2_HOST, bật DMA |
| TFT CS / DC / RESET / BLK | 10 / 9 / 8 / 21 | PWM cho BLK cần chân điều khiển đèn nền TFT tương thích |
| SD SCK / MOSI / MISO / CS | 17 / 18 / 16 / 15 | HSPI / SPI3_HOST, tách biệt với TFT |
| PCM5102A BCLK / LRCK / DIN | 4 / 5 / 6 | I2S; chân SCK của DAC nối GND |
| TPA6132A2 CTRL / DET | 47 / 48 | Tùy chọn; bo mạch thực tế phải đưa ra được các chân này |
| Lên / Xuống / Trái / Phải / Chọn | 38 / 39 / 40 / 41 / 42 | Nối công tắc xuống GND, dùng `INPUT_PULLUP` |
| USB D− / D+ | 19 / 20 | USB CDC gốc cho Serial/log (GPIO19/20) |
| UART0 TX / RX | 43 / 44 | Dự phòng để phục hồi/gỡ lỗi |

Sơ đồ chân này giả định GPIO38/48 còn trống trên đúng loại bo mạch N16R8 đang
dùng. Một số phiên bản DevKitC dùng các chân này cho LED RGB onboard, còn
GPIO39–42 có thể bị chiếm bởi JTAG ngoài. Kiểm tra schematic và nhãn chân trên
bo mạch trước khi hàn. Tránh dùng GPIO0, 3, 45 và 46 cho các nút bấm/điện trở kéo
cố định vì đây là các chân strapping. Không nối vào các chân flash octal/PSRAM
của module (GPIO26–37, vị trí chính xác tùy theo module). GPIO19/20 là USB; cấu
hình build bật `ARDUINO_USB_MODE=1` và `ARDUINO_USB_CDC_ON_BOOT=1` để log
`Serial` đi qua USB gốc trên module N16R8 trần. Giữ UART0 trống để phục hồi nếu
USB gốc đang bận.

Màn hình được cấu hình dọc 170×320, xoay 0, ST7789, với offset cột 35 pixel.
Màn hình từ các nhà cung cấp khác nhau có thể khác nhau; cần kiểm tra vùng hiển
thị, hướng xoay/offset và liệu chân BLK có nhận tín hiệu PWM logic hay không
trước khi lắp hoàn chỉnh. GPIO21 chỉ xuất PWM cho BL khi TFT có đầu vào điều
khiển đèn nền mức logic phù hợp. Không điều khiển trực tiếp một LED từ GPIO.
Nếu đèn nền trên bo mạch đã nối cố định lên cao, muốn chỉnh độ sáng cần thay
driver/đường mạch.

## Đấu dây âm thanh và lưu trữ

- ESP32 GPIO4/5/6 nối tới PCM5102A BCLK/LRCK/DIN. Với bo GY-PCM5102 màu tím,
  cấp VIN 5 V, tuyệt đối không đưa 5 V vào A3V3. Nối chân SCK của DAC xuống GND
  để chạy I2S 3 dây với PLL; không để chân này nổi.
- Đưa tín hiệu analog LOUT–AGND–ROUT (hoặc L–G–R) vào đầu vào single-ended của
  TPA6132A2. Kiểm tra đúng schematic của bo breakout và nhãn LP/LN/RP/RN: cấu
  hình single-ended của TI nối các đầu vào `+` xuống đất và đưa tín hiệu vào các
  đầu vào `−` tương ứng. Không tự suy đoán cực tính từ nhãn in mờ trên bo.
- Ngõ ra PCM5102A có thể đạt 2.1 Vrms. Bắt đầu với gain TPA thấp và giới hạn
  âm lượng phần mềm để tránh méo tiếng và mức tai nghe không an toàn. Firmware
  giới hạn âm lượng phần mềm ở mức 14/21 và lưu trong Preferences. Đặt các tụ
  bypass của nhà sản xuất amplifier gần nguồn cấp; cặp 100–470 µF và 100 nF gần
  amplifier là lựa chọn bulk/ceramic hữu ích. Nếu dùng hai giắc tai nghe, thêm
  điện trở 4.7–10 Ω nối tiếp trên mỗi nhánh L/R và kiểm tra giới hạn tải/nhiệt.
- TPA CTRL tùy chọn (GPIO47) được kéo xuống thấp khi khởi động và lên cao sau
  khi khởi động xong, giúp tắt tiếng amplifier trong lúc boot. DET (GPIO48,
  `INPUT_PULLUP`) được đọc mỗi giây một lần và giả định tích cực mức thấp (cắm
  = LOW); chỉ hiển thị ở màn hình About và không tự động tắt tiếng. Kiểm tra
  đúng cực tính của bo breakout trước khi dựa vào nó.
- Không nối trực tiếp ngõ ra PCM5102A vào tai nghe.
- Ổ microSD trần cần 3.3 V và logic 3.3 V. Module có regulator và mạch chuyển
  mức có thể nhận 5 V; hãy theo schematic của module và kiểm tra nguồn cấp trước
  khi nối. Định dạng thẻ FAT32. Firmware gắn SD ở tần số thấp an toàn 10 MHz bằng
  `SD.begin(Pins::sdCs, sdSpi, 10000000, "/sd", 10)`
  (`max_files = 10`, đủ cho quét thư mục đệ quy); sau khi xác nhận dây ngắn và
  thẻ ổn định, có thể tăng tần số cẩn thận. Cần kiểm tra trên phần cứng thực tế
  tên tệp dài UTF-8 và độ phủ đầy đủ chữ hoa/thường tiếng Việt của font
  `u8g2_font_unifont_t_vietnamese1`.

## firmware 

- TFT dùng DMA qua FSPI/SPI2_HOST; SD dùng HSPI/SPI3_HOST. Quét đầu vào chạy
  trong một task FreeRTOS nhỏ và gửi sự kiện nút bấm về vòng lặp chính/UI. Nút
  SELECT phát sự kiện nhấn ngắn khi nhả, và phát sự kiện nhấn giữ sau 850 ms,
  nên giữ SELECT không bao giờ vô tình kích hoạt phát/tạm dừng/phát trước khi
  chuyển màn hình. UI chỉ vẽ lại khi có thay đổi (dirty-driven) khoảng 30 FPS;
  I2S dùng DMA.
- **Watchface → Home / Quick Shade / Thông báo**: khởi động vào Watchface (giờ,
  ngày, pin, Wi-Fi, trạng thái BLE/ANCS, bài đang phát và lyric hiện tại).
  `UP`/giữ `MENU` mở Quick Shade (Độ sáng, Tắt tiếng, Giữ màn hình, BLE
  Companion, Tìm iPhone); `DOWN` mở Thông báo iPhone; `RIGHT` mở Now Playing khi
  đang phát; `SELECT` mở Home 5 mục (Music, Radio, YTMusic, Thông báo, Cài đặt);
  `LEFT` trong Home quay về Watchface. **Music** luôn mở thư viện thẻ
  SD (kể cả khi một bài đang phát; nó tô sáng bài local đang phát) và quét đệ
  quy tới 3 cấp thư mục, hỗ trợ `.mp3`, `.wav`, `.flac`, `.m4a` và `.ogg` (khả
  năng giải mã tùy định dạng/tần số lấy mẫu; nhắm tới 48 kHz trở xuống), sắp xếp
  bài theo đường dẫn tối đa 200 bài. Trong **Library**, `LEFT` quay về Home;
  chọn bài local đang phát sẽ mở Now Playing mà không phát lại từ đầu; giữ
  `SELECT` sẽ dừng phát đang hoạt động (hoặc quay về Home kèm thông báo khi đã
  dừng).
- **Now Playing**: Lên/Xuống chỉnh âm lượng, Trái/Phải đổi bài local (dùng
  `currentTrackIndex`), Select tạm dừng/tiếp tục, giữ Select sẽ dừng radio hoặc
  quay về Home trong khi vẫn tiếp tục phát nhạc local. Thanh tiến trình chỉ cập
  nhật khi đang phát nhạc local. Ảnh bìa được đọc từ tệp `.jpg` cùng tên cạnh
  bài nhạc, co giãn vừa khung 130×130 (tối đa 1040×1040 px vì TJpgDec chỉ co tới
  1/8 và làm tròn lên kích thước; ảnh lớn hơn hiển thị `COVER TOO BIG`, ảnh
  521–1040 px tự chuyển sang tỉ lệ 1/8, còn ~66–130 px), có thể tắt trong
  Settings hoặc trên trang web.
- **Radio**: Home → Radio liệt kê các kênh nghe nhanh cấu hình sẵn trên thiết
  bị. Stream radio và bài YouTube Music (qua YTMusicServer) cũng có thể phát từ
  trang điều khiển bằng trình duyệt. Metadata tên bài/nghệ sĩ của stream (ICY/ID3)
  được phân tích và hiển thị ở Now Playing.
- **Tìm kiếm YTMusic trên thiết bị**: Home → YTMusic tự kết nối tới YTMusicServer:
  thử URL `ytmServer` đã cấu hình trước, nếu không thì gửi gói dò UDP `YTMUSRV?`
  trên cổng 8766 và lần lượt thử URL active gần nhất, URL `ytmServer` đã lưu
  trong NVS, URL Cloudflare `publicUrl` đã lưu, rồi `http://192.168.0.5:8765`.
  Kiểm tra `/api/status` trước khi tải `/api/feed?tab=trending&page=0&limit=10&meta=1`;
  URL gốc hoạt động được và URL công khai do server báo sẽ được lưu vào NVS
  (`ytmActive`, `ytmPublic`). Kết quả phân trang 10 bài/trang và chỉ **3 trang
  (30 bài) nằm trong RAM** tại một thời điểm. Bấm Xuống ở bài cuối đã tải sẽ tự
  lấy trang tiếp theo (`page=1,2,...`), loại bỏ trang xa bài đang chọn nhất;
  bấm Lên ở đầu danh sách sẽ lấy trang trước, dùng lại ngay từ RAM nếu trang đó
  còn trong bộ nhớ đệm. Khi phát hết một bài, tự chuyển sang bài kế tiếp (tải
  thêm trang nếu cần); nếu stream dừng khoảng giữa bài, tự tải lại chính bài đó
  từ đầu tối đa 2 lần rồi mới chuyển bài. Dùng Lên/Xuống để duyệt kết quả và
  Select để phát. `RIGHT` mở bàn phím tìm kiếm trên thiết bị (cùng bàn phím 7
  hàng; `GO` chạy `/api/search?q=...&limit=10&page=0&meta=1`); `LEFT` quay về
  Home. Giữ Select ở màn hình đang tải/kết quả sẽ mở **SERVER ADDRESS** để nhập
  IP hoặc link Cloudflare (điền sẵn giá trị `ytmServer` hiện tại; `DEL`,
  `CLEAR`, `DOT`, `GO`; `GO` lưu vào NVS và kết nối lại). Nhập `192.168.0.5`
  trần sẽ thành `http://192.168.0.5:8765`, còn host `….trycloudflare.com` trần
  sẽ thành `https://….trycloudflare.com`.
  Khi phát kết quả, stream `/stream/<id>.mp3`, đặt tên bài/nghệ sĩ cho Now
  Playing, yêu cầu `/lyrics/<id>.lrc` trước (fallback sang LRCLIB), và tải
  `/cover/<id>.jpg?size=256` trên task `ytm-cover` riêng để ảnh bìa hiện ra
  trong khung Now Playing khi tải xong (JPEG được giữ trong RAM khi phát; trong
  lúc chờ hoặc nếu không có ảnh sẽ hiển thị `YTMUSIC`). URL Cloudflare Quick
  Tunnel vẫn đổi mỗi khi server khởi động lại, nên `publicUrl` cuối chỉ là
  phương án dự phòng cho tới khi thiết bị làm mới được từ `/api/status` trong LAN.
- **Lời bài hát**: Lên/Xuống, Trái/Phải và Select vẫn hoạt động khi lời bài hát
  theo thời gian đang hiển thị. LRC đồng bộ xuất hiện sau 15 giây không thao tác
  nếu có trong Now Playing (chỉ khi màn hình thức và không bị overlay che); đổi
  bài local khi lời đang hiển thị vẫn giữ màn hình lời trong lúc tải tệp kế
  tiếp. Ngủ/thức không làm mất Lyrics: lần bấm phím đầu tiên khi màn hình ngủ
  chỉ đánh thức và bị nuốt, sau đó `lyricIndex` được tính lại ngay, marquee và
  hiệu ứng được reset; xem mục “Ngủ/thức, Keep Screen On, Screen Timeout &
  Lyrics” và “iOS Companion, Find My & tiết kiệm pin” bên dưới.
  Mở rộng tùy biến lời bài hát 2D cho cả TFT
  (Settings → Display → Lyric settings, danh sách 16 dòng cuộn bằng Up/Down,
  Left/Right chỉnh giá trị, giữ Select để quay lại) và Web UI (Màn hình & lyric):
  - **Phông chữ:** Cơ bản / Mảnh / Đậm; **Tỉ lệ chữ:** 75% / 100% / 150%.
  - **Căn lề**, **Bố cục:** 5 dòng hoặc dòng hiện tại.
  - **Màu chữ:** 8 màu (Trắng, Vàng, Xanh cyan, Hồng, Xanh lá, Cam, Tím, Đỏ).
  - **Chế độ màu:** Một màu / Cầu vồng từng dòng / Cầu vồng chuyển động.
  - **Màu thứ hai (chuyển sắc):** Tắt hoặc 8 màu, tạo gradient ngang cho dòng
    đang hát.
  - **Hiệu ứng xuất hiện:** Mờ dần / Pop / Bay lên / Rơi xuống / Trượt.
  - **Hiệu ứng biến mất:** Mờ dần / Đi lên / Đi xuống / Thu nhỏ.
  - **Chuyển động khi hiện:** Đứng yên / Sóng / Nảy / Trôi nổi / Đung đưa.
  - **Khoảng cách chữ & dòng:** 80–140%; **Giới hạn chữ mỗi dòng:** 20–100 ký tự;
    **CHỮ IN HOA** (hỗ trợ chữ tiếng Việt có dấu); **Chạy chữ dài**; **Offset**
    ±50 ms mỗi lần (phạm vi ±60.000 ms, lưu Preferences dạng int32 mili giây).
  - Các tùy chọn **3D không tương thích** (cỡ chữ 3D, khoảng cách 3D, bối cảnh
    thế giới 3D) đã được lược bỏ khỏi cả TFT và Web UI.
- Tệp `.lrc` local dùng UTF-8; bỏ qua thẻ metadata, tách nhiều mốc thời gian
  trên cùng một dòng, sắp xếp dòng theo thời gian và giữ tối đa 200 dòng. Nếu
  thiếu `.lrc` local, LRCLIB `/api/get` chính xác và fallback `/api/search` được
  truy vấn từ một task FreeRTOS chạy nền (nên việc chờ TLS không làm treo vòng
  lặp UI/âm thanh). Các lệnh ghi `.lrc` / `.lrc.miss` local đang chờ được xếp
  hàng (tối đa 6 mục) và ghi ra khi phát SD local dừng hoặc chuyển sang radio để
  không làm gián đoạn việc đọc âm thanh; nếu hàng đầy, mục cũ nhất được ghi ngay
  lập tức. Tải lên tệp `.lrc` sẽ xóa mọi marker `.lrc.miss` khớp tên.
- **Cổng Wi-Fi**: SSID `music DIY by khaidz`, mật khẩu `music1234`, truy cập
  qua `http://music.local` (mDNS) khi cùng LAN hoặc `http://192.168.4.1` trên
  AP. Bàn phím trên màn hình nhận SSID tối đa 32 byte và mật khẩu WPA2 tối đa
  63 ký tự. Nó dùng một bộ đệm quét async dùng chung, kết nối/lưu tối đa 8 mạng
  (dọn khóa NVS cũ), xóa mạng đã lưu, hiển thị mã QR AP, điều khiển phát/cài
  đặt và tìm/tải âm thanh trực tuyến cùng ảnh bìa. AP bị tắt sau khi kết nối
  Wi-Fi mới ổn định (khớp SSID 500 ms) và khởi động lại; các lần thử kết nối
  hết hạn sau 20 giây. Nếu AP đã bị tắt cho một mạng đã lưu mà mạng đó mất
  trong 30 giây, hotspot sẽ tự bật lại để thiết bị vẫn truy cập được. Hotspot
  cũng có thể bật/tắt thủ công; nếu bị tắt khi không có mạng station nào kết
  nối, nó cũng tự bật lại sau 30 giây.
- **Settings → About** hiển thị phiên bản firmware, bo màn hình/DAC, IP hiện tại
  (STA hoặc AP), heap trống, PSRAM trống, trạng thái phát hiện tai nghe, trạng
  thái BLE (đã kết nối/đang chờ/tắt), Bark (đã cấu hình/chưa có key) và trạng
  thái AP. Độ sáng lưu luôn ≥ 5 %; trên Quick Shade xoay vòng 20–100 % và slider
  web giới hạn 5–100 % để màn hình không thể tối hoàn toàn. PWM đèn nền chỉ bằng
  0 khi `displayAsleep`; Find ESP32 nháy 100 %/5 % khi đang thức.
- **Tìm nhạc trực tuyến (YTMusicServer)**: thẻ tìm kiếm trên trang điều khiển
  bằng trình duyệt truy vấn trực tiếp một máy chủ YTMusicServer (đã bật CORS):
  `/api/feed?tab=trending|vpop|usuk|lofi|ballad|remix&page=N&limit=20&meta=1`
  cho gợi ý và `/api/search?q=...&tab=<category>&page=N&limit=20&meta=1` cho
  tìm kiếm tự do. Nút **Trang tiếp theo →** xuất hiện khi server báo còn
  `hasMore`. Bấm một chip danh mục khi ô tìm kiếm vẫn còn từ khóa sẽ tìm lại
  từ khóa đó trong danh mục đã chọn thay vì thay bằng feed thịnh hành chung
  (V-Pop → `vpop`, US-UK → `us-uk`, Lo-Fi → `lofi`, Ballad → `ballad`, Remix →
  `remix`). Web UI tích hợp sẵn của server cũng có nút trang tiếp theo, tìm
  theo danh mục và tự động chuyển bài. Kết quả hiển thị ảnh bìa, tên bài, nghệ
  sĩ, album và thời lượng. **Phát** gửi URL stream của bài tới máy phát
  (`/api/control` action `url`, kèm `name`, `artist`, `saveUrl`, `lyricUrl` và
  `coverUrl` để Now Playing trên TFT cũng tải và hiển thị ảnh bìa); **Lưu SD**
  mở sheet Lưu hiện có trỏ tới URL `/download/<id>.mp3` của server (có
  `Content-Length`) và truyền `lyricUrl` cùng `coverUrl`; sheet có các tùy chọn
  **Lưu kèm lời bài hát .lrc** và **Lưu kèm ảnh bìa .jpg**, firmware lưu tệp
  `<name>.jpg` (kiểm tra là JPEG, tối đa 2 MB) cạnh file MP3. `/api/save/options`
  cũng trả về `coverUrl` cho stream YTMusic đang phát. Với nhạc YTMusic phát từ
  trang điều khiển, việc poll trạng thái nhận biết khi stream trên ESP32 kết
  thúc và tự động gửi bài kế tiếp trong danh sách đã tải (hoặc tải trang kế tiếp
  trước). URL server mặc định là `http://192.168.0.5:8765` và có thể đổi trong
  mục **Kết nối máy chủ (IP / Cloudflare)** đang mở của thẻ: nhập IP LAN
  (`192.168.0.5`, `192.168.0.5:8765`) hoặc dán link Cloudflare
  (`https://….trycloudflare.com`). Cả trình duyệt và firmware đều chuẩn hóa IP/host
  trần thành `http://`/`https://` (thêm `:8765` cho host LAN) trước khi lưu; giá
  trị được lưu vào NVS với khóa `ytmServer` qua action `/api/control`
  `ytm_server` và dùng chung với màn hình server trên TFT, còn `/api/state` báo
  `ytmServer` cùng các URL `ytmActive`/`ytmPublic` do TFT phát hiện được. URL
  Quick Tunnel cũng hoạt động khi trình duyệt ở ngoài LAN, nhưng đổi mỗi lần
  tunnel khởi động lại.
- Trang điều khiển bằng trình duyệt poll `/api/state` mỗi 1,5 giây và chỉ lấy
  `/api/tracks` khi `libraryVersion` hoặc `trackCount` thay đổi, giữ nguyên vị
  trí cuộn và control đang focus trong lúc kéo. Văn bản admin/trạng thái và các
  trang kết quả dùng UTF-8.
  Tải lên bị giới hạn ở phần mở rộng âm thanh/lời/bìa cho phép và tên tệp an
  toàn FAT32, được dọn sạch khi lỗi; tải xuống giới hạn 25 MB (ảnh bìa 2 MB,
  kiểm tra magic bytes JPEG), chạy lần lượt qua `/api/download` + `/api/job`,
  và ghi qua tệp tạm `.part`. URL gửi tới `/download` hoặc `/api/download` phải
  bắt đầu bằng `https://`; chỉ URL đích chuyển hướng mới được chuyển sang
  `http://`. Tải xuống/tìm kiếm HTTP tự xử lý chuyển hướng thủ công và giải mã
  `Transfer-Encoding: chunked`.
- Phát MP3/WAV/FLAC/M4A/OGG từ thẻ SD, stream radio và YouTube Music (qua
  YTMusicServer) được tích hợp; khả năng giải mã stream phụ thuộc định dạng và
  tần số lấy mẫu của nguồn phát.
- ESP32-S3 không hỗ trợ Bluetooth Classic A2DP. Cần dùng bộ truyền ngoài nếu
  muốn nghe qua tai nghe Bluetooth.

## iOS Companion, Find My & tiết kiệm pin

### Cài đặt iPhone nhanh
1. **Bật BLE Companion + ghép nối:** trên máy bật `BLE Companion` (Quick Shade
   hoặc Web UI) và bật `ANCS`; trên iPhone vào Cài đặt → Bluetooth → chọn
   **CBI Music S3** (tên quảng bá **CBI Music**) → Pair/Allow. Khi được hỏi, bật
   **Share System Notifications / Chia sẻ thông báo hệ thống**. Nếu không thấy,
   vào Cài đặt → Bluetooth → CBI Music S3 → bật chia sẻ thông báo, và Cài đặt →
   Thông báo → Chia sẻ thông báo → bật cho ứng dụng cần nhận. Ghép nối lỗi cũ:
   bấm **Xóa ghép nối BLE** trên máy (hoặc Cài đặt → BLE (iPhone)) và “Quên
   thiết bị này” trên iPhone rồi ghép lại.
2. **Shortcuts tự động khi kết nối Bluetooth:** Shortcuts → Automation → New
   Automation → Bluetooth → “When **CBI Music S3** connects” → thêm hành động
   **Set Volume 100 %** (và Alarm/Alert nếu muốn) → chọn **Run Immediately**.
   Nhờ vậy hai phím HID Volume Up + Play/Pause khi Tìm iPhone tác động vào âm
   lượng 100 % và trạng thái phát/tạm dừng để dễ định vị máy.
3. **Bark Critical Alert:** cài app **Bark** trên iPhone, lấy device key, cấp
   quyền thông báo và bật **Critical Alerts** (Cài đặt → Thông báo → Bark →
   Critical Alerts). Trên Web UI → **Find My**: nhập máy chủ Bark (mặc định
   `https://api.day.app`) và Bark key dạng password → **Lưu key** → bật **Bark
   Critical Alert**. ESP32 cần Wi-Fi; key chỉ lưu trong NVS và không hiển thị
   lại. Nếu muốn dùng BLE khi không có Wi-Fi, chọn chế độ `Auto` hoặc `Chỉ BLE`.
4. **Tùy chọn:** bật **AMS** nếu muốn iPhone chia sẻ trạng thái phát nhạc; bật
   **Tăng tốc BLE media** để giảm độ trễ (đánh đổi pin); bật **Bíp nhẹ qua tai
   nghe** cho Find ESP32 (chỉ kêu khi phát hiện tai nghe ở GPIO48).

### Điều khiển vật lý
| Màn hình / trạng thái | Nút | Hành động |
|---|---|---|
| Bất kỳ (đang ngủ) | Bất kỳ phím | Chỉ đánh thức màn hình, phím đầu tiên bị nuốt |
| Watchface | `SELECT` | Mở Home (5 mục) |
| Watchface | `UP` / giữ `MENU` | Mở Quick Shade |
| Watchface | `DOWN` | Mở Thông báo (đánh dấu đã đọc) |
| Watchface | `RIGHT` | Now Playing nếu đang phát |
| Quick Shade | `UP/DOWN`, `SELECT`, `LEFT/MENU` | Chọn 5 mục / đổi-giá trị / quay lại Watchface |
| Home | `UP/DOWN`, `SELECT`, `LEFT/MENU` | Chọn ứng dụng / mở / quay về Watchface |
| Settings (6 nhóm) | `UP/DOWN`, `SELECT`, `LEFT`/giữ `MENU` | Chọn nhóm/mục, đổi giá trị, quay lại |
| Thông báo | `UP/DOWN`, `SELECT`, `LEFT/MENU` | Duyệt, xem chi tiết/ẩn chi tiết, quay lại Watchface |
| Popup thông báo | Bất kỳ phím | Đóng popup, trở lại màn hình nền (Lyrics được giữ) |
| Cuộc gọi đến | `RIGHT` / `LEFT` / phím khác | Nghe (Positive) / Từ chối (Negative) / ẩn overlay |
| Find ESP32 | Bất kỳ phím | Dừng tìm máy, khôi phục âm lượng, quay lại màn trước |
| Now Playing / Lyrics | `UP/DOWN`, `LEFT/RIGHT`, `SELECT` | Âm lượng, đổi bài local (giữ Lyrics), tạm dừng/phát tiếp (giữ Select: dừng radio về Watchface / quay về Watchface với nhạc local) |

### Chính sách ngủ/thức
- Timeout màn hình được **tạm hoãn** khi một trong các điều kiện đúng:
  `caffeine` (Keep Screen On), `scrTimeout == 0` (tắt hẹn giờ), hoặc
  `lyricAwake && showLyrics && isPlaying && !paused && lyricCount > 0`.
- Popup ANCS / cuộc gọi đến / Find ESP32 tạm thời không để timeout tắt màn hình
  trong lúc overlay đang hoạt động; đóng overlay sẽ trở lại màn hình nền ban
  đầu.
- Năm tình huống kiểm thử gợi ý:
  1. **Timeout & nuốt phím:** `scrTimeout=30`, caffeine/lyricAwake tắt, Now
     Playing → sau 30 s màn tắt, nhạc vẫn chạy; `UP` đầu chỉ đánh thức (không
     tăng âm lượng), `UP` lần hai mới tăng âm lượng.
  2. **Ngủ ở Lyrics:** vào Lyrics, để màn ngủ, chờ 5–10 s, bấm `SELECT` → thức
     nhưng vẫn ở Lyrics, `lyricIndex` được tính lại ngay, marquee/anim reset;
     bấm `SELECT` lần nữa mới tạm dừng/phát tiếp.
  3. **Tự mở Lyrics 15 s & giữ màn hình:** bật `caffeine`, ở Now Playing không
     bấm 15 s → tự mở Lyrics; chờ quá `scrTimeout` màn vẫn thức; tắt caffeine →
     ngủ sau timeout; đặt `scrTimeout=0` → không tự ngủ.
  4. **Lyric awake:** `lyricAwake=true` giữ màn hình khi đang phát
     lyric; tạm dừng → ngủ sau timeout; phím đầu khi ngủ chỉ đánh
     thức và giữ Lyrics.
  5. **Overlay & trở lại Lyrics:** gửi thông báo mới khi màn đang ngủ → tự thức
     + popup; phím bất kỳ đóng popup, trở lại đúng Lyrics; cuộc gọi đến: `RIGHT`
     nghe, `LEFT` từ chối, phím khác ẩn; Find ESP32 ưu tiên cao nhất, phím bất
     kỳ dừng và quay lại Lyrics.

### `/api/control` — các action mới
| Action | Tham số | Mô tả |
|---|---|---|
| `ble` | `value=0/1` (bắt buộc) | Bật/tắt BLE Companion; tắt sẽ giải phóng BLE và đóng popup/call |
| `ble_reset_pair` | — | Xóa toàn bộ bond BLE, xóa bộ đệm thông báo/cuộc gọi |
| `ancs` | `value=0/1` (bắt buộc) | Bật/tắt ANCS, lưu `ancsEn` |
| `ams` | `value=0/1` (bắt buộc) | Bật/tắt AMS, lưu `amsEn` |
| `find_mode` | `value=0/1/2` | `0` Auto, `1` Bark only, `2` BLE only; lưu `findMode` |
| `bark` | ít nhất một trong `value`, `server`, `key` | Bật/tắt Bark và/hoặc cập nhật server (chuẩn hóa, thêm `https://` nếu thiếu, bỏ `/` cuối) / key (≤128 ký tự, không khoảng trắng/điều khiển); kiểm tra hết rồi mới lưu; key không trả lại |
| `ble_media_boost` | `value=0/1` (bắt buộc) | Bật/tắt connection interval ngắn, lưu `bleBoost` |
| `find_beep` | `value=0/1` (bắt buộc) | Bật/tắt bíp tìm máy, lưu `findBeep` |
| `caffeine` | `value=0/1` (bắt buộc) | Giữ màn hình (RAM-only); nếu đang ngủ thì đánh thức |
| `screen_timeout` | `value` | Bắt buộc chuỗi chỉ gồm chữ số, giá trị thuộc `{0,30,60,120,300}`; sai trả HTTP 400 JSON; lưu `scrTimeout` |
| `lyric_awake` | `value=0/1` (bắt buộc) | Bật/tắt Lyric awake, lưu `lyricAwake` |
| `find_iphone` | — | Gửi Bark Critical Alert hoặc lệnh HID tùy `findMode`/Bark/Wi-Fi/BLE; trả JSON lỗi 409/503/500 khi không gửi được |
| `find` | — | Đánh thức màn hình và chạy Find ESP32 (nháy đèn + bíp nhẹ nếu có tai nghe) |

Mọi nhánh thành công đều trả `200 application/json` với `{"ok":true}`. Giá trị
boolean mới dùng kiểm tra nghiêm ngặt (`0/1`, `true/false`, `on/off`); riêng
`screen_timeout` chỉ nhận chuỗi số nguyên không âm.

## Lưu vào SD, Nhạc đã lưu và Quản lý SD (Web UI v1.4.0)

Trang web offline duy nhất (`/`, lưu trong flash dưới dạng chuỗi `PROGMEM`
`ADMIN_PAGE_HTML` trong `src/web_ui.h`; chỉ dùng CSS/JS/SVG inline, không CDN hay
font ngoài) giữ các thẻ điều khiển gốc trong tab **Điều khiển** và thêm hai khu
vực tối ưu cho cảm ứng:

- **Lưu vào SD (Now Playing / Đang phát)**: biểu tượng tải xuống SD mở bottom
  sheet với nguồn phát hiện tại (hoặc khóa `Đã có trên SD` khi đang phát bài
  local), tối đa 6 nguồn trực tuyến gần đây để chọn nhanh, và tên tệp an toàn
  FAT32 có thể sửa (điền sẵn từ `Artist - Title`, phần mở rộng đoán từ URL/HTTP
  `Content-Type`). Thư mục đích chọn từ các thư mục SD thật. Nếu nguồn có lời
  bài hát đã cache, `Lưu kèm lời bài hát .lrc (nếu có)` được tích sẵn và ghi
  cạnh file âm thanh cùng tên gốc. Trước khi tải, UI dò link (HTTP HEAD/GET
  metadata), rồi kiểm tra gắn SD, thư mục và trùng tên. Tên trùng cho các lựa
  chọn `Hủy` / `Đổi tên tự động (_1, _2…)` / `Ghi đè`. Khi xác nhận, một job
  được đẩy qua `webJobQueue` hiện có (`JOB_SAVE`) dùng đường mạng mới trong
  `src/main.cpp`: đọc HTTP có đệm 4 KB → tệp tạm `.part` trên SD → chỉ đổi tên
  khi thành công 100 %. Lỗi mạng hoặc hủy sẽ xóa tệp tạm. Thẻ điều khiển và
  sheet poll `/api/save/status` để hiển thị `Lưu SD → Đang lưu X% (Hủy) → Đã lưu
  / Lỗi` và tự động làm mới thư viện SD, danh sách thư mục và badge nhạc đã lưu
  sau khi lưu.
- **Nhạc đã lưu (Saved music)**: biểu tượng SD+notes (có badge số lượng tùy
  chọn) mở drawer trượt vào mà không làm gián đoạn phát nhạc. Nó dùng chỉ mục
  SD quét nền tìm âm thanh firmware hỗ trợ (`.mp3`, `.wav`, `.flac`, `.m4a`,
  `.ogg`), hiển thị thư mục/dung lượng và badge `.lrc`, có tìm kiếm theo tên tệp
  và chip lọc thư mục. Bấm vào sẽ phát ngay (`/api/sd/play`); menu `⋮` từng mục có Phát
  ngay, xem trước `.lrc`, mở thư mục trong **Quản lý SD**, và Xóa (có checkbox
  xóa `.lrc` khớp tên). Trạng thái rỗng có nút `Gắn lại SD`. Firmware không có
  hàng đợi phát, nên cố ý bỏ các hành động liên quan hàng đợi.
- Tab **Quản lý SD**: thẻ dung lượng (trạng thái gắn `Đã gắn`/`Chưa gắn`/`Lỗi`,
  thanh đã dùng/tổng, dung lượng trống, số lượng thư mục/âm thanh/`.lrc`, nút
  `Ngắt an toàn (Unmount)` và `Gắn lại (Remount)` an toàn), chip lọc cuộn ngang
  (`Tất cả | Nhạc | Lời (.lrc) | Thư mục | Tệp tạm (.part/.tmp) | Khác`),
  breadcrumb + Lên, tìm kiếm, sắp xếp (tên, dung lượng, loại, mới nhất theo
  timestamp SD), chuyển danh sách/lưới, và phân trang (`48` mục/trang, `Tải
  thêm`). Có icon SVG inline theo từng loại, dung lượng/số mục con và badge.
  Bấm thư mục để mở; bấm âm thanh để phát ngay; tệp `.lrc`/`.txt` dưới 64 KB mở
  xem trước chỉ đọc; tệp khác hiển thị thông tin. Hành động ngữ cảnh `⋮`:
  Phát ngay (âm thanh), Tải về điện thoại (stream từng khối 4 KB), Đổi tên (ép
  đúng phần mở rộng; hỏi đổi tên `.lrc` khớp tên), Di chuyển (chọn thư mục), Sao
  chép (đệm 4 KB, kiểm tra dung lượng trống, tệp tạm `.part` rồi đổi tên), Thông
  tin (đường dẫn, dung lượng, định dạng), Xóa (xác nhận; hỏi xóa `.lrc` khớp
  tên; xóa bài đang phát sẽ dừng phát). `Chọn`/nhấn giữ vào chế độ chọn nhiều
  với thanh gắn dưới (Chọn tất cả, Bỏ chọn, Di chuyển, Xóa). FAB (+): tạo thư
  mục, tải tệp từ điện thoại lên (multipart streaming nhiều tệp trực tiếp vào
  SD qua callback upload của WebServer → `.part` → đổi tên, không đệm toàn bộ
  tệp; tiến trình phần trăm từng tệp và Hủy), dọn tệp tạm (`.part`/`.tmp`),
  quét lại thư viện. Trạng thái quét hiển thị trên thẻ dung lượng
  (`Đang quét…` / `Đang cập nhật…`) và các danh sách tự làm mới khi quét xong.

### Chỉ mục SD quét nền

Thay vì quét toàn bộ thẻ đồng bộ trong một lần gọi HTTP (trước đây có thể giữ
`sdLock` rất lâu và làm rớt kết nối Web UI), firmware dùng một chỉ mục SD dùng
chung trong `src/main.cpp` (`SdIndexCache`, `processSdIndexScan()`):

- Mỗi vòng `loop()` chỉ xử lý một lát khoảng `3000 µs` dưới `sdLock`, mở/đóng
  từng thư mục an toàn và không giữ khóa khi trả về; dừng ngay nếu có job tải/lưu
  (`downloadBusy`) hoặc thẻ bị ngắt/gắn lại.
- Một lượt quét xây dựng đồng thời thư viện phát nhạc (`tracks[]`, tối đa 200
  bài, độ sâu 3), thống kê thẻ (tối đa 2000 mục, độ sâu 7), danh sách **Nhạc đã
  lưu** (tối đa 300 bài, độ sâu 6), cây thư mục cho hộp chọn đích (tối đa 219
  thư mục) và danh sách tệp tạm (tối đa 400 đường dẫn).
- Mọi thao tác ghi/đổi tên/xóa/sao chép/upload/lưu tải/xóa tệp tạm đều đánh dấu
  chỉ mục “bẩn” và sinh số thế hệ mới (`invalidateSdStorageCache()`). Nếu lượt
  quét đang chạy bị cũ giữa chừng, nó hủy an toàn rồi quét lại từ đầu; chỉ mục
  cũ vẫn được phục vụ cho tới khi lượt mới hoàn tất.
- `/api/sd/storage`, `/api/saved`, `/api/sd/folders` trả thêm `scanning`/`valid`/
  `truncated` (riêng storage vẫn có `libraryScanning` để tương thích UI). UI tự
  thăm dò lại khi `scanning` còn bật. `POST /api/sd/rescan` trả `202` và xếp
  hàng quét lại; `POST /api/sd/clean_temp` trả `202` kèm `pending: true` nếu chỉ
  mục chưa sẵn sàng.

### API HTTP mới (`src/main.cpp`)

- Luồng lưu: `GET /api/save/options`, `POST /api/save/probe`,
  `GET /api/save/probe_result?id=`, `POST /api/save/check`,
  `POST /api/save/start` (`url`, `folder`, `filename`, `dupe`,
  `withLyric`), `GET /api/save/status`, `POST /api/save/cancel`.
- Thư viện đã lưu: `GET /api/saved?q=&folder=`.
- Quản lý SD: `GET /api/sd/storage`, `GET /api/sd/list`
  (`path`, `filter`, `sort`, `order`, `q`, `offset`, `limit` ≤ 50),
  `GET /api/sd/folders?exclude=`, `GET /api/sd/preview?path=`,
  `GET /api/sd/download?path=`, `POST /api/sd/mkdir`, `POST /api/sd/rename`,
  `POST /api/sd/move`, `POST /api/sd/copy`, `POST /api/sd/delete`,
  `POST /api/sd/clean_temp`, `POST /api/sd/play`, `POST /api/sd/unmount`,
  `POST /api/sd/remount`, `POST /api/sd/rescan`, `POST /api/sd/upload?folder=`.
- `/api/state` hiện cũng trả về `trackPath` và `sourceUrl` để UI hiển thị tệp SD
  và nhận biết nguồn trực tuyến đủ điều kiện để lưu.

### An toàn và giới hạn

- Mọi đường dẫn SD đều đi qua `sdNormalizePath()`: từ chối `..`, `\`, byte NUL,
  phân đoạn rỗng/dấu chấm, tên hệ thống (`.`, tên ẩn, `System Volume
  Information`, `wifi.txt`, `wifi.json`, `config.json`, `settings.json`,
  `cbi-config.json`, `cbi-player.json`), đường dẫn quá dài và ký tự không hợp lệ
  FAT32. Các tệp hệ thống này bị ẩn khỏi danh sách và được bảo vệ khỏi đổi
  tên/di chuyển/sao chép/xóa/ghi đè. Di chuyển/sao chép thư mục vào chính nó
  hoặc thư mục con của nó bị từ chối (`into_self`); di chuyển trong cùng thẻ dùng
  `rename` trực tiếp.
- Truy cập SD được tuần tự hóa bằng semaphore `sdMutex`; metadata/trạng thái dùng
  `saveMutex`. Các thao tác thay đổi SD và job lưu loại trừ lẫn nhau với
  `downloadBusy` (HTTP 409 khi bận); upload/đổi tên/xóa/job lưu dừng phát SD
  local trước để việc đọc I2S không bị hỏng. `webJobQueue` vẫn có `maxWebJobs = 4`;
  chỉ một job tải xuống/lưu chạy tại một thời điểm.
- **Không lưu trực tiếp được**: link HLS/playlist (`.m3u8`, `.m3u`, `.pls`),
  stream live/ICY, `text/html`, JSON, content type không phải âm thanh, phản hồi
  không chunked mà không rõ độ dài, tệp trên 25 MB, scheme sai/không hỗ trợ và
  nguồn khi Wi-Fi mất kết nối. Probe trả lý do rõ ràng và khóa nút lưu. Lưu ý
  server từ xa có thể bỏ qua yêu cầu range/HEAD và chỉ gửi metadata cho tới khi
  probe đóng kết nối.
- Upload/sao chép ghi qua `.part` và đổi tên khi hoàn tất; bản sao kiểm tra dung
  lượng trống và giữ ít nhất 64 KB dự phòng. Xóa/dọn cần xác nhận; tệp tạm chỉ
  giới hạn `.part`/`.tmp`.
- Chỉ mục SD quét nền có giới hạn: thống kê tối đa 2000 mục / độ sâu 7; thư viện
  phát tối đa 200 bài / độ sâu 3; nhạc đã lưu tối đa 300 bài / độ sâu 6; cây
  thư mục tối đa 219 mục; danh sách tệp tạm tối đa 400 đường dẫn. Khi vượt giới
  hạn, cờ `truncated` được bật và UI hiển thị `Quét nhanh (giới hạn)`. Liệt kê
  SD (`/api/sd/list`) đọc trực tiếp một thư mục mỗi trang và chỉ dò chi tiết
  `.lrc`/số mục con cho trang trả về trong ngân sách khoảng 180 ms. Dọn tệp tạm
  chỉ xóa các đường dẫn `.part`/`.tmp` đã ghi nhận trong chỉ mục. Xem trước chỉ
  hỗ trợ `.lrc`/`.txt` dưới 64 KB.
- Toàn bộ tài nguyên UI đều inline và thân thiện offline: không CDN, font ngoài,
  JS hay CSS ngoài. Trang được lưu dưới dạng chuỗi raw PROGMEM và phục vụ bằng
  `send_P`.

## Tác vụ và giới hạn hiện tại

Âm thanh, UI và trạng thái WebServer có một chủ sở hữu duy nhất là vòng lặp chính,
trong khi Wi-Fi, LwIP, worker tra lời bài hát (`lyricWorkerTask`), worker
tìm/dò YTMusic (`ytmWorkerTask`), worker tải ảnh bìa (`ytm-cover`) và worker mạng
web (`networkWorkerTask`) chạy trong các task FreeRTOS riêng. Callback của stack
NimBLE (host task) chỉ đẩy sự kiện ANCS/HID vào hàng đợi/bộ đệm có mutex; toàn
bộ xử lý ANCS/AMS/HID, UI và trạng thái vẫn chạy trong vòng lặp chính. Yêu cầu
Bark được xếp vào `webJobQueue` (`JOB_BARK`) và gửi trong `networkWorkerTask`
(không chặn vòng lặp phát nhạc). Các tác vụ tải
xuống (`/download` / `/api/download`) chạy bất đồng bộ qua `webJobQueue`
(`maxWebJobs = 4`) và báo tiến trình qua `/job` và `/api/job`, chuyển các lệnh
phát về vòng lặp chính qua `playbackQueue`. Các yêu cầu search/feed tới
YTMusicServer được thực hiện trực tiếp bởi trang điều khiển trình duyệt, và bởi
`ytmWorkerTask` của ESP32 cho màn hình YTMusic trên thiết bị; stream đã chọn,
tải lưu vào SD và tải `.lrc`/ảnh bìa tùy chọn đi qua firmware. Chỉ
`/api/control?action=url`, lựa chọn kết quả YTMusic trên TFT và các kênh radio
cấu hình sẵn gọi `playRadio()`; các handler web chạy từ vòng lặp chính, trong
khi tác vụ bất đồng bộ gửi lệnh phát qua `playbackQueue`. Mở nhiều kết nối TLS
đồng thời (stream + worker lời + worker web) làm tăng áp lực DRAM nội bộ, nên
chỉ cho phép một lần tải SD tại một thời điểm (`downloadBusy`).

Upload, tải xuống và quét lại thủ công đều dừng phát local trước khi truy cập
thẻ; ghi/sao chép/xóa/đổi tên cũng dừng phát local để an toàn. Chỉ mục SD nền
không dừng phát: nó nhường `sdLock` sau từng lát ngắn và hoãn lại trong lúc job
tải/lưu đang giữ `downloadBusy`. Lượt quét lại thủ công (`POST /api/sd/rescan`)
xếp hàng và chạy trong `loop()` thay vì chặn HTTP. Phát radio stream qua Wi-Fi
không bị ảnh hưởng bởi thao tác SD local.

## bảo mật

Tất cả yêu cầu HTTPS hiện dùng `WiFiClientSecure::setInsecure()` nên chứng chỉ
server không được xác thực. Đây là đánh đổi DIY/tiện lợi, chỉ phù hợp với mạng
gia đình tin cậy và stream không nhạy cảm; không đưa trang admin của máy phát ra
Internet công khai hoặc gửi thông tin đăng nhập quan trọng qua mạng không tin
cậy. Nếu cần HTTPS chắc chắn, hãy cài CA bundle hoặc chứng chỉ pin và bỏ
`setInsecure()`.

`barkKey` được lưu trong NVS và không bao giờ trả về qua `/api/state`, không ghi
log; URL Bark chứa key chỉ nằm trong job `JOB_BARK` và được xóa khỏi
`webJobs[].arg1` ngay khi `networkWorkerTask` hoàn tất. Khi dùng Bark, hãy bảo
vệ thiết bị và trang admin trong mạng tin cậy.

## thiết lập môi trường 

`platformio.ini` dùng `qio_opi`, flash 16 MB, OPI PSRAM, USB CDC khi khởi động
(`monitor_dtr = 0`, `monitor_rts = 0`) và bảng partition tùy chỉnh với hai slot
ứng dụng OTA 5 MB cùng SPIFFS. Dự án dùng C++20 và phiên bản thư viện được ghim
(`GFX Library for Arduino@1.5.0`, `ESP32-audioI2S@4.0.0`, `TJpg_Decoder@1.1.0`,
`ArduinoJson@7.4.2`, `U8g2@2.36.17`, `QRCode`, `NimBLE-Arduino@^2.3.0`). Xem
`platformio.ini` để biết dependencies chính xác. Bản v1.4.0 dùng khoảng 59,4 %
Flash app (3.116.094 / 5.242.880 B mỗi slot OTA) và 28,8 % RAM tĩnh
(94.256 / 327.680 B); xem chi tiết trong mục “API, NVS & tài nguyên”.

Trước khi hàn: kiểm tra sơ đồ GPIO của đúng bo mạch carrier, cực tính
TPA6132A2 LP/LN/RP/RN, kích thước/offset/xoay của ST7789 và tương thích PWM BLK,
nguồn cấp SD (module 3.3 V hay 5 V) và mạch
sạc/bảo vệ LiPo. Sau đó kiểm tra theo thứ tự: DMA TFT, gắn SD ở 10 MHz, I2S
PCM5102A ở âm lượng thấp, TPA/giắc tai nghe và cực tính phát hiện tai nghe, rồi
Wi-Fi + stream + lời bài hát + upload/download cổng web, kiểm tra độ liên tục
âm thanh và heap/PSRAM trống.
