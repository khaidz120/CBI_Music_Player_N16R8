# YTMusicServer (Termux / LAN / Cloudflare Tunnel)

Máy chủ **YouTube Music** gọn nhẹ chạy trực tiếp trên **Termux (Android)**, dùng chung với firmware ESP32-S3 **CBI_Music_Player_N16R8** trong repo này.

Mã nguồn được chuyển đổi từ [SmartPhoneMini_Public/YouTubeServer](https://github.com/Xuandz231/SmartPhoneMini_Public/tree/main/YouTubeServer) (GPL-3.0).

## 1. Tính năng

- **Tìm kiếm & gợi ý nhạc:** `/api/feed` với 6 danh mục (`trending`, `vpop`, `usuk`, `lofi`, `ballad`, `remix`) và `/api/search` tìm theo từ khóa.
- **Tìm kiếm theo danh mục:** bấm một danh mục (ví dụ `Remix`) sẽ xóa ô tìm kiếm và tải feed của danh mục đó; khi tìm kiếm trong danh mục, server tự ghép thêm hint danh mục (ví dụ `Sơn Tùng` + `remix`) nếu từ khóa chưa có, không ghép lặp.
- **Phân trang:** hỗ trợ `page`, `limit`, `meta=1` và trả về `hasMore`; Web UI có nút **Trang tiếp theo →** khi còn bài.
- **Web UI tích hợp sẵn:** tìm kiếm, chọn danh mục, phát nhạc, ảnh bìa, lời bài hát chạy theo thời gian, tự động chuyển bài và tự phát lại khi stream dừng giữa bài.
- **Phát & tải MP3:** `/stream/<id>.mp3` và `/download/<id>.mp3` dùng chung bộ đệm MP3 đã chuyển mã (`ytmusicserver_mp3_cache`, tối đa 128 MB). Khi file đã có trong bộ đệm, `/stream` trả file tĩnh có `Content-Length`, `Accept-Ranges: bytes`, `Connection: close`, hỗ trợ `Range` và `?t=<giây>` (trả `206 Partial Content`) để phát tiếp/seek chính xác; với User-Agent VLC/ESP32 server pacing theo bitrate (burst đầu 48 KB rồi ~1x realtime) để tránh đầy socket buffer gây treo/timeout. Nếu chưa có, `/stream` gửi HTTP header sớm rồi chuyển mã ffmpeg trực tiếp và chỉ ghi bộ đệm khi ffmpeg kết thúc thành công (không bị hủy). Mỗi IP chỉ giữ stream mới nhất: yêu cầu `/stream` mới tự hủy stream/ffmpeg cũ để tránh tích tụ tiến trình khi đổi bài liên tục. Trước khi phát/tải sẽ probe URL upstream và tự thử client/URL khác khi googlevideo trả `403`.
- **Ảnh bìa JPEG vuông:** `/cover/<id>.jpg?size=300` (size 64–1024 px), tương thích `TJpgDec` trên ESP32.
- **Lời bài hát:** tự động lấy từ **LRCLIB** → **YouTube Music (`ytmusicapi`)** → **Phụ đề YouTube (`yt-dlp`)**; trả `.lrc` đồng bộ hoặc JSON.
- **Tự động phát tiếp:** Web UI tự chuyển bài khi hết bài; nếu stream kết thúc sớm giữa bài sẽ tải lại bài đó từ đầu (tối đa 2 lần) trước khi chuyển bài.
- **Dọn tệp tạm:** tự quét và xóa các tệp `.part` mồ côi cũ hơn 15 phút khi khởi động và trong chu kỳ dọn cache MP3.
- **Tìm server tự động:** UDP discovery cổng `8766`, lưu IP LAN và Cloudflare URL vào `server_info.txt`.
- **Cloudflare Quick Tunnel:** tự mở link công khai `https://*.trycloudflare.com` mà không cần mở port modem.
- **Ổn định mạng chậm:** `ytmusicapi` có timeout ngắn và tự fallback sang `yt-dlp`; `yt-dlp` cũng có `socket_timeout`/giới hạn retry. IP LAN được ưu tiên lấy từ `wlan`/`eth` để không bị nhầm IP VPN/tun.
- **CORS mở:** cho phép Web UI nhúng trong firmware gọi trực tiếp từ trình duyệt.

## 2. Cấu trúc thư mục

| File | Chức năng |
| --- | --- |
| `server.py` | HTTP server, UDP responder, API tìm kiếm/feed, stream/download MP3, cover, lyrics, Web UI tích hợp |
| `ytmusic_helpers.py` | Tìm FFmpeg/cloudflared, phát hiện IP LAN (ưu tiên Wi-Fi/Ethernet), làm sạch tên bài, lấy lyrics |
| `requirements.txt` | Gói Python cần thiết (`yt-dlp`, `ytmusicapi`) |
| `start_termux.sh` | Khởi động nhanh trên Termux (tự gọi `termux-wake-lock` nếu có) |
| `start_cloudflare.sh` | Mở Cloudflare Quick Tunnel độc lập |
| `server_info.txt` | *(Tự sinh khi chạy, không commit)* Local IP, cổng HTTP/UDP và link Cloudflare |

## 3. Cài đặt trên Termux (Android)

```bash
pkg update && pkg upgrade -y
pkg install -y python ffmpeg cloudflared
pip install --upgrade pip
pip install -r requirements.txt
chmod +x start_termux.sh start_cloudflare.sh
```

> Nếu `ytmusicapi` lỗi trên bản Android cũ, server vẫn chạy với fallback `yt-dlp` + `lrclib.net`. Nên cài thêm `termux-api` để dùng `termux-wake-lock`.

## 4. Chạy server

### Chạy LAN nội bộ

```bash
./start_termux.sh
```

Đổi cổng nếu cần:

```bash
PORT=9000 UDP_PORT=9001 ./start_termux.sh
```

Hoặc chạy trực tiếp:

```bash
python3 server.py --host 0.0.0.0 --port 8765 --udp-port 8766
```

Khi khởi động, server in và lưu vào `server_info.txt` thông tin dạng:

```text
YTMusicServer v1.4.3
Bind:       0.0.0.0:8765
Local IP:   192.168.0.5
All IPs:    192.168.0.5
Port:       8765
UDP Port:   8766
Local URL:  http://192.168.0.5:8765
Public URL: https://....trycloudflare.com (Cloudflare Tunnel)
```

Kiểm tra nhanh:

```bash
cat server_info.txt
curl http://127.0.0.1:8765/api/status
```

### Mở port ra ngoài bằng Cloudflare Tunnel

Cách 1 — chạy gộp:

```bash
./start_termux.sh --tunnel
```

Cách 2 — chạy 2 phiên Termux riêng:

```bash
# Phiên 1
./start_termux.sh

# Phiên 2
./start_cloudflare.sh
```

Link công khai dạng `https://<random>.trycloudflare.com` được tự ghi vào `server_info.txt` và trả về trong `/api/status.publicUrl`.

> **Lưu ý:** Quick Tunnel miễn phí nhưng đổi URL mỗi lần khởi động lại `cloudflared`. Cần URL cố định thì dùng Named Tunnel trên Cloudflare Dashboard.

## 5. Web UI tích hợp

Mở `http://<LOCAL_IP>:8765/` hoặc link Cloudflare trên điện thoại/PC.

- Ô tìm kiếm + nút **Tìm**: gọi `/api/search?q=...&tab=<category>&page=0&limit=20&meta=1`.
- Các chip **Thịnh hành / V-Pop / US-UK / Lo-Fi / Ballad / Remix**:
  - Nếu ô tìm kiếm trống: tải feed danh mục tương ứng.
  - Nếu ô tìm kiếm còn từ khóa: tìm lại từ khóa đó trong danh mục vừa chọn.
- **Trang tiếp theo →**: chỉ hiện khi server trả `hasMore: true`; khi hết bài hiện **Đã hết danh sách**.
- Bấm bài để phát qua thẻ `<audio>`; khi hết bài tự chuyển bài tiếp theo (nếu cần sẽ tải trang kế tiếp). Nếu stream dừng sớm trước ~80% thời lượng bài, player tự tải lại bài từ đầu tối đa 2 lần.
- Hiển thị ảnh bìa, lời bài hát đồng bộ và nút tải MP3 / `.lrc`.

## 6. API Endpoints

| Method | Đường dẫn | Mô tả |
| --- | --- | --- |
| `GET` | `/` | Web UI tích hợp sẵn |
| `GET` | `/api/status` | Trạng thái server: `ok`, `version`, `localIp`, `allIps`, `port`, `udpPort`, `localUrl`, `publicUrl`, `ffmpeg`, `ytDlp`, `ytMusicApi`, `cloudflared`, `uptimeSec`, `cacheEntries` |
| `GET` | `/api/feed?tab=trending&page=0&limit=20&meta=1` | Gợi ý theo danh mục: `trending`, `vpop`, `usuk`, `lofi`, `ballad`, `remix` |
| `GET` | `/api/search?q=<tu-khoa>&tab=<category>&page=0&limit=20&meta=1` | Tìm bài hát (ưu tiên `ytmusicapi`, fallback `yt-dlp`) |
| `GET` | `/api/track/<id>` | Metadata bài hát và các URL media |
| `GET` | `/cover/<id>.jpg?size=300` | Ảnh bìa JPEG vuông baseline (`size` 64–1024 px), có cache |
| `GET` | `/api/lyrics/<id>?title=&artist=&dur=` | JSON lời bài hát (`ok`, `source`, `synced`, `lrc`, `plain`) |
| `GET` | `/lyrics/<id>.lrc` | Tệp `.lrc` UTF-8 |
| `GET` | `/stream/<id>.mp3?t=0&br=128` | Stream MP3 (từ cache dạng file tĩnh hỗ trợ `Range`/`?t=`, hoặc ffmpeg trực tiếp rồi lưu cache; `t`: giây bắt đầu, `br`: 64/96/128/192/256/320 kbps) |
| `GET` | `/download/<id>.mp3?br=128` | Tải MP3 hoàn chỉnh có `Content-Length` (tối đa 24 MB) |
| `GET` | `/api/audio_url/<id>` | URL âm thanh gốc từ YouTube (JSON) |

### Phân trang

- `limit` mặc định `20`, tối đa `50`; tổng pool mỗi truy vấn tối đa `100` bài (cache 10 phút).
- Khi có `meta=1`, server trả về object:

```json
{
  "items": [ { "id": "...", "title": "...", "artist": "...", "album": "...", "dur": 240, "coverUrl": "/cover/....jpg?size=300", "streamUrl": "/stream/....mp3", "downloadUrl": "/download/....mp3", "lyricsUrl": "/lyrics/....lrc" } ],
  "page": 0,
  "limit": 20,
  "hasMore": true,
  "tab": "remix",
  "query": "nhạc remix việt hay"
}
```

- Không truyền `meta=1`: trả về mảng JSON như phiên bản cũ (tương thích ngược).
- Trang đầu chỉ tải đúng số bài cần thiết để phản hồi nhanh; trang sau được tải và gộp vào cache khi cần.
- Với `/api/search`, `tab` là gợi ý danh mục: `vpop` → thêm `vpop`, `usuk` → `us-uk`, `lofi` → `lofi`, `ballad` → `ballad`, `remix` → `remix`; `trending` không thêm gì.

### UDP Auto-Discovery (cổng mặc định `8766`)

- Gửi `YTMUSRV?` → nhận `YTMUSRV <PORT>`
- Gửi `YTSRV?` → nhận `YTSRV <PORT>` (tương thích bản gốc)

## 7. Kết nối với ESP32-S3 (`CBI_Music_Player_N16R8`)

Repo này gồm cả firmware trong thư mục gốc và server trong `ytmusicserver/`.

- **TFT YTMusic:** Home → YTMusic tự dò server: URL đã cấu hình (`ytmServer`) → UDP discovery `YTMUSRV?` → URL active gần nhất (`ytmActive`) → Cloudflare URL đã lưu (`ytmPublic`) → `http://192.168.0.5:8765`.
- **Danh sách trên TFT:** tải 10 bài/trang qua `page=0,1,2,...&limit=10&meta=1`; giữ tối đa 3 trang trong RAM; cuộn xuống cuối tự tải trang kế tiếp, cuộn lên đầu tải lại trang trước.
- **Tự phát bài tiếp:** khi hết bài TFT tự chuyển bài kế tiếp (và tự tải trang nếu cần). Nếu stream dừng giữa bài, firmware phát tiếp chính bài đó từ vị trí đã nghe (`?t=<giây>`) thay vì phát lại từ đầu (tối đa 4 lần thử mỗi bài).
- **Phát nhạc:** `/stream/<id>.mp3?t=0`; ảnh bìa Now Playing tải từ `/cover/<id>.jpg?size=256`.
- **Lưu vào thẻ SD:** dùng `/download/<id>.mp3` kèm tùy chọn lưu `/lyrics/<id>.lrc` và `/cover/<id>.jpg` (`.jpg` đặt cùng tên file nhạc).
- **Cấu hình server:** trên TFT giữ Select ở màn hình loading/kết quả để mở bàn phím **SERVER ADDRESS**, hoặc trên Web UI firmware nhập IP / link Cloudflare tại mục **Kết nối máy chủ (IP / Cloudflare)**; lưu vào NVS `ytmServer`.
- **Web UI firmware:** thẻ **Tìm nhạc trực tuyến** gọi trực tiếp YTMusicServer, có phân trang **Trang tiếp theo →**, tìm theo danh mục đang chọn, tự động gửi bài kế tiếp khi bài đang phát kết thúc và hỗ trợ lưu `.lrc` + ảnh bìa.

Xem chi tiết firmware tại [`../README.md`](../README.md).

## 8. Kiểm tra nhanh & xử lý lỗi

```bash
# Trạng thái
curl http://127.0.0.1:8765/api/status

# Feed trang 0, 10 bài
curl "http://127.0.0.1:8765/api/feed?tab=remix&page=0&limit=10&meta=1"

# Tìm trong danh mục Remix
curl "http://127.0.0.1:8765/api/search?q=Son%20Tung&tab=remix&page=0&limit=10&meta=1"

# Tải ảnh bìa 256px
curl -o cover.jpg "http://127.0.0.1:8765/cover/<VIDEO_ID>.jpg?size=256"
```

- **Tìm kiếm chậm / `ytmusicapi search fallback`:** YouTube phản hồi chậm; server tự chuyển sang `yt-dlp`. Cập nhật `pip install -U yt-dlp ytmusicapi`.
- **YouTube báo 403 / không phát được:** cập nhật `yt-dlp`; kiểm tra `ffmpeg -version`.
- **Không kết nối được từ ESP32:** kiểm tra cùng Wi-Fi, `localUrl` trong `/api/status` phải là IP `192.168.x.x` (không phải IP VPN/tun), thử `curl http://<IP>:8765/api/status` từ thiết bị khác.
- **Port bị chiếm:** đổi `PORT` / `UDP_PORT` khi chạy.
- **Cloudflare URL đổi:** Quick Tunnel cấp URL mới sau mỗi lần chạy lại; dùng Named Tunnel nếu cần cố định.
- **Termux bị ngủ:** tắt tối ưu pin cho Termux và bật `termux-wake-lock`.
- **Bảo mật:** server bind `0.0.0.0` và **không có xác thực**. Khi bật Cloudflare Tunnel, bất kỳ ai có link đều truy cập được; không chia sẻ link công khai khi không cần.

## 9. Giấy phép

Dự án gốc: [SmartPhoneMini_Public/YouTubeServer](https://github.com/Xuandz231/SmartPhoneMini_Public/tree/main/YouTubeServer), giấy phép **GPL-3.0**.
