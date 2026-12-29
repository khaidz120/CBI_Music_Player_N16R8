# Music ESP32-S3 — CBI Music Player N16R8

Ghi chú firmware/thiết kế (v1.3.0) cho máy nghe nhạc ESP32-S3 N16R8 với màn hình
ST7789 1.9 inch, PCM5102A, microSD và 5 nút bấm vật lý. Firmware được chia thành
bốn ứng dụng trên Home: **Music** (thư viện thẻ SD), **Radio** (các kênh nghe
nhanh trên thiết bị), **YTMusic** (tìm kiếm trực tuyến và phát stream ngay trên
thiết bị), và **Settings** (Wi-Fi, màn hình, lời bài hát, âm thanh, lưu trữ,
thông tin thiết bị), cùng một trang điều khiển bằng trình duyệt ngay trên thiết bị.

## YTMusicServer đi kèm

Mã nguồn server YouTube Music chạy trên Termux/LAN/Cloudflare Tunnel nằm trong
[`ytmusicserver/`](ytmusicserver/) và được đóng gói cùng firmware trong repo này.
Xem hướng dẫn cài đặt, API phân trang/tìm kiếm theo danh mục, Web UI và cách
kết nối ESP32-S3 tại [`ytmusicserver/README.md`](ytmusicserver/README.md).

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
| Đo pin ADC1 | 1 | Qua cầu phân áp 100k/100k từ pin LiPo |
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

Đo pin yêu cầu cầu phân áp 100k/100k từ cực dương pin tới GPIO1, có chung GND;
tuyệt đối không nối trực tiếp điện áp LiPo vào GPIO. Thêm tụ 100 nF từ GPIO1
xuống GND để lọc nhiễu chuyển mạch trên mạch phân áp. Phần trăm pin chỉ là ước
lượng thô theo điện áp, không phải đo bằng chip quản lý năng lượng. Dùng mạch
sạc/bảo vệ LiPo (có bảo vệ tế bào và đường sạc) cho hoạt động di động.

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

## Hành vi firmware

- TFT dùng DMA qua FSPI/SPI2_HOST; SD dùng HSPI/SPI3_HOST. Quét đầu vào chạy
  trong một task FreeRTOS nhỏ và gửi sự kiện nút bấm về vòng lặp chính/UI. Nút
  SELECT phát sự kiện nhấn ngắn khi nhả, và phát sự kiện nhấn giữ sau 850 ms,
  nên giữ SELECT không bao giờ vô tình kích hoạt phát/tạm dừng/phát trước khi
  chuyển màn hình. UI chỉ vẽ lại khi có thay đổi (dirty-driven) khoảng 30 FPS;
  I2S dùng DMA.
- **Home** gồm Music, Radio, YTMusic và Settings. **Music** luôn mở thư viện thẻ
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
  nếu có trong Now Playing; đổi bài local khi lời đang hiển thị vẫn giữ màn hình
  lời trong lúc tải tệp kế tiếp. Mở rộng tùy biến lời bài hát 2D cho cả TFT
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
  (STA hoặc AP), heap trống, PSRAM trống, trạng thái phát hiện tai nghe và trạng
  thái AP. Trên thiết bị, độ sáng xoay vòng 20–100 %; slider trên web giới hạn
  5–100 % để màn hình không thể bị tối hoàn toàn.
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

## Lưu vào SD, Nhạc đã lưu và Quản lý SD (Web UI v1.3.0)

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
  chọn) mở drawer trượt vào mà không làm gián đoạn phát nhạc. Nó quét thẻ SD
  tìm âm thanh firmware hỗ trợ (`.mp3`, `.wav`, `.flac`, `.m4a`, `.ogg`), hiển
  thị thư mục/dung lượng và badge `.lrc`, có tìm kiếm theo tên tệp và chip lọc
  thư mục. Bấm vào sẽ phát ngay (`/api/sd/play`); menu `⋮` từng mục có Phát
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
  quét lại thư viện.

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
- Kết quả nhạc đã lưu bị giới hạn (300 bài / 2000 mục đã duyệt / độ sâu 6); liệt
  kê SD duyệt một thư mục mỗi trang; thống kê dung lượng duyệt tối đa 2000 mục /
  độ sâu 7. Xem trước chỉ hỗ trợ `.lrc`/`.txt` dưới 64 KB.
- Toàn bộ tài nguyên UI đều inline và thân thiện offline: không CDN, font ngoài,
  JS hay CSS ngoài. Trang được lưu dưới dạng chuỗi raw PROGMEM và phục vụ bằng
  `send_P`.

## Tác vụ và giới hạn hiện tại

Âm thanh, UI và trạng thái WebServer có một chủ sở hữu duy nhất là vòng lặp chính,
trong khi Wi-Fi, LwIP, worker tra lời bài hát (`lyricWorkerTask`), worker
tìm/dò YTMusic (`ytmWorkerTask`), worker tải ảnh bìa (`ytm-cover`) và worker mạng
web (`networkWorkerTask`) chạy trong các task FreeRTOS riêng. Các tác vụ tải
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

Upload, tải xuống và quét lại SD đều dừng phát local trước khi truy cập thẻ.
Không ghi/quét lại SD trong khi một bài local đang mở. Phát radio stream qua
Wi-Fi và không bị ảnh hưởng bởi thao tác SD local.

## Ghi chú bảo mật

Tất cả yêu cầu HTTPS hiện dùng `WiFiClientSecure::setInsecure()` nên chứng chỉ
server không được xác thực. Đây là đánh đổi DIY/tiện lợi, chỉ phù hợp với mạng
gia đình tin cậy và stream không nhạy cảm; không đưa trang admin của máy phát ra
Internet công khai hoặc gửi thông tin đăng nhập quan trọng qua mạng không tin
cậy. Nếu cần HTTPS chắc chắn, hãy cài CA bundle hoặc chứng chỉ pin và bỏ
`setInsecure()`.

## Flash và thiết lập

`platformio.ini` dùng `qio_opi`, flash 16 MB, OPI PSRAM, USB CDC khi khởi động
(`monitor_dtr = 0`, `monitor_rts = 0`) và bảng partition tùy chỉnh với hai slot
ứng dụng OTA 5 MB cùng SPIFFS. Dự án dùng C++20 và phiên bản thư viện được ghim
(`GFX Library for Arduino@1.5.0`, `ESP32-audioI2S@4.0.0`, `TJpg_Decoder@1.1.0`,
`ArduinoJson@7.4.2`, `U8g2@2.36.17`, `QRCode`). Xem `platformio.ini` để biết
dependencies chính xác.

Trước khi hàn: kiểm tra sơ đồ GPIO của đúng bo mạch carrier, cực tính
TPA6132A2 LP/LN/RP/RN, kích thước/offset/xoay của ST7789 và tương thích PWM BLK,
nguồn cấp SD (module 3.3 V hay 5 V), tụ 100 nF của cầu phân áp pin và mạch
sạc/bảo vệ LiPo. Sau đó kiểm tra theo thứ tự: DMA TFT, gắn SD ở 10 MHz, I2S
PCM5102A ở âm lượng thấp, TPA/giắc tai nghe và cực tính phát hiện tai nghe, rồi
Wi-Fi + stream + lời bài hát + upload/download cổng web, kiểm tra độ liên tục
âm thanh và heap/PSRAM trống.
