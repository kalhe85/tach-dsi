# Tách! — máy ảnh sáng tạo cho Nintendo DSi

![Ảnh chụp màn hình](docs/screenshots.png)

Homebrew cho DSi / DSi XL dùng **cả camera trước lẫn camera sau**, chụp 640×480, rồi thêm bộ lọc, vẽ, dán sticker, đóng khung và lưu JPEG vào thẻ SD.

## Cài đặt

Máy cần chạy được homebrew ở **chế độ DSi** (ví dụ Unlaunch + TWiLight Menu++).

1. Chép `tach.nds` vào thẻ SD.
2. Mở bằng TWiLight Menu++. Nếu app báo "Cần Nintendo DSi", vào cài đặt riêng của file `.nds` và chọn chạy ở *DSi mode*.

DS / DS Lite không dùng được (không có camera, RAM chỉ 4 MB). Flashcard thường chỉ chạy ở chế độ DS nên cũng không dùng được.

## Chụp

| Chế độ | Kết quả |
|---|---|
| Đơn | Một camera |
| Lồng | Chụp camera thứ nhất, app tự chuyển sang camera kia, ảnh thứ hai nằm trong ô nhỏ |
| Ghép | Hai camera chia đôi khung hình |

Phần cứng DSi chỉ bật được một camera tại một thời điểm, nên hai chế độ sau chụp lần lượt hai tấm.

| Nút | Máy ảnh | Chỉnh ảnh |
|---|---|---|
| A / L / R | Chụp | A: dán sticker · L: hoàn tác · R: làm lại |
| X | Đổi camera | Lật sticker |
| Y | Hẹn giờ (tắt / 3 / 10 giây) | "Đóng dấu" sticker nhiều lần |
| ← → | Đổi bộ lọc xem trực tiếp | Đổi bộ lọc / khung, hoặc xoay sticker |
| ↑ ↓ | | Độ đậm bộ lọc, hoặc phóng/thu sticker |
| SELECT | Đổi chế độ | |
| START | Thư viện | Lưu |
| B | Huỷ tấm thứ hai | Bỏ sticker / quay lại |

L + R + START + SELECT: thoát app.

## Chỉnh ảnh

- **20 bộ lọc** — đổi lúc nào cũng được, nét vẽ và sticker không bị ảnh hưởng.
- **6 cọ**: bút, neon, dạ quang, cầu vồng, phun sơn, tẩy; 3 cỡ, 13 màu.
- **32 sticker** — kéo để di chuyển, kéo chấm vàng để xoay và phóng, chạm ra ngoài để dán.
- **7 khung**, có khung in ngày tháng theo đồng hồ của máy.
- Hoàn tác / làm lại tối đa 64 bước (ít hơn nếu nét rất lớn).

Ảnh lưu ở `/DCIM/100TACH0/TACHxxxx.JPG`; mỗi lần lưu là một file mới. Thư viện cũng mở được ảnh JPEG khác trong `/DCIM` để sửa (tối đa khoảng 0,5 megapixel), kể cả ảnh app Camera gốc lưu trên thẻ SD. App chỉ cho xoá ảnh do chính nó tạo.

## Build

Cần [BlocksDS](https://blocksds.skylyrac.net) (đã build với 2.1.0):

```bash
make
```

- `source/filters.c` — thêm bộ lọc màu chỉ cần thêm một dòng vào bảng `F[]`.
- `tools/stickers.py` — sticker là SVG; sửa xong chạy `python3 tools/gen_assets.py` (cần Pillow, NumPy, Node + Playwright).
- `tests/run.sh <ảnh> <thư mục ra>` — test phần xử lý ảnh trên PC với AddressSanitizer.

## Giấy phép

Mã nguồn, sticker và icon của Tách! dùng giấy phép [MIT](LICENSE).

Thành phần bên ngoài giữ giấy phép riêng: libnds / BlocksDS (Zlib), [stb_image](https://github.com/nothings/stb) (public domain), font [Baloo 2](https://github.com/google/fonts/tree/main/ofl/baloo2) (OFL, xem `tools/fonts/OFL.txt`).
