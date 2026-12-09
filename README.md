# CS160-APCS26-Finance-Manager

## 1. Đã thêm những gì?

Phần bổ sung là **ngân sách chi tiêu theo tháng**, nằm trong Statistics.
Bạn có thể đặt một mức tiền dự định chi, rồi xem đã chi bao nhiêu, còn lại
bao nhiêu hoặc đã vượt mức bao nhiêu. Chương trình cũng tính mức có thể chi
mỗi ngày đến hết tháng.

Ví dụ: bạn đặt ngân sách ăn uống 4 triệu đồng cho tháng 12. Khi thêm giao dịch
chi ăn uống, phần Statistics sẽ lấy các giao dịch đó để tính lại ngân sách.
Bạn không cần nhập lại số tiền đã chi vào phần ngân sách.

Có hai loại ngân sách:

- **Overall expenses:** ngân sách cho tổng chi tiêu của tất cả danh mục.
- **Ngân sách theo danh mục:** chỉ theo dõi một danh mục, như Food & Dining (Ăn uống).

Mỗi tháng và mỗi loại/danh mục chỉ có một ngân sách. Đặt lại cùng tháng và
cùng danh mục sẽ sửa mức cũ, không tạo thêm bản trùng. Ngân sách không tự
lặp lại sang tháng sau.

## 2. Cách sử dụng trên chương trình

1. Từ Dashboard, chọn **7. Reports & Statistics**.
2. Chọn **5. Monthly Spending Budgets**.
3. Nhập một ngày thuộc tháng cần xem. Ví dụ `15-12-2026` nghĩa là xem cả tháng 12/2026.
   Nhấn Enter để dùng ngày hôm nay, tức chọn tháng hiện tại.
4. Chương trình hiển thị các ngân sách của tháng đó, sau đó cho chọn:
   - **1. Set / update budget:** đặt hoặc sửa ngân sách. Chọn `0` cho tổng chi tiêu,
     hoặc chọn số thứ tự danh mục, rồi nhập số tiền, chẳng hạn `4m` là 4 triệu đồng.
   - **2. Remove budget:** chọn ngân sách và xác nhận xóa.
   - **0. Back:** quay về Dashboard.

Có thể nhập `/cancel` ở bước nhập dữ liệu để hủy thao tác đang làm.
Sau khi lưu hoặc xóa thành công, chương trình tự lưu dữ liệu, quay về Dashboard
và hiện thông báo kết quả; không yêu cầu nhấn Enter thêm.

Nếu tháng chưa có ngân sách, chương trình báo `No budgets set for this month.`
Bạn vẫn có thể chọn `1` để tạo ngân sách mới.

## 3. Các con số được tính như thế nào?

Chương trình chọn các giao dịch **Expense** có ngày nằm từ đầu đến cuối tháng.
Nếu là ngân sách danh mục, chỉ lấy giao dịch có đúng ID danh mục đó;
nếu là ngân sách tổng, lấy mọi danh mục. Chi tiêu được cộng từ tất cả các ví.

| Thông tin trên màn hình | Ý nghĩa |
|---|---|
| Monthly budget | Mức ngân sách bạn đã đặt |
| Spent | Tổng chi tiêu đã ghi nhận trong tháng được chọn |
| Remaining | Ngân sách trừ số tiền đã chi, khi chưa vượt mức |
| Over budget by | Số tiền đã chi nhiều hơn ngân sách |
| Days remaining | Số ngày còn lại của tháng, tính cả hôm nay |
| Available per day | Số tiền còn có thể chi mỗi ngày |

Công thức khi vẫn còn ngân sách và tháng chưa kết thúc:

```text
Ngân sách còn lại = Ngân sách đã đặt - Tổng chi tiêu
Mức chi mỗi ngày = Ngân sách còn lại / Số ngày còn lại
```

Kết quả mức chi/ngày được làm tròn xuống đến đồng. Nếu đã dùng hết hoặc vượt
ngân sách, mức chi/ngày là 0. Với tháng tương lai, số ngày tính là toàn bộ
số ngày trong tháng; với tháng đã kết thúc, không tính mức chi/ngày.

Ví dụ: ngân sách 4.000.000 đồng, đã chi 1.000.000 đồng, còn 20 ngày:

```text
Monthly budget        4.000.000 VND
Spent                 1.000.000 VND
Remaining             3.000.000 VND
Within budget.
Days remaining        20
Available per day     150.000 VND
```

Nếu đã chi 4.500.000 đồng, màn hình sẽ báo `Over budget by 500.000 VND`.
Đây là cảnh báo để theo dõi, không chặn bạn thêm giao dịch chi tiêu.

Các quy tắc cần biết:

- Giao dịch định kỳ chỉ được tính khi đã được ghi thành giao dịch Expense.
  Chương trình không tự dự đoán các khoản định kỳ chưa phát sinh.
- Giao dịch đã ghi ngày tương lai trong tháng cũng được tính vào `Spent` để
  dành trước ngân sách. Vì vậy, số này có thể khác Dashboard vốn chỉ tính đến hôm nay.
- Ngân sách tổng và ngân sách danh mục được tính riêng. Ví dụ, mức chi/ngày
  của ăn uống không tự giảm theo số tiền còn lại của ngân sách tổng.
- Khi sửa hoặc xóa giao dịch, lần mở báo cáo ngân sách tiếp theo sẽ tính lại
  từ danh sách giao dịch hiện có, không dùng số tổng cũ.

## 4. Những file nào được thêm hoặc chỉnh sửa?

| File | Thay đổi và vai trò |
|---|---|
| `include/domain/SpendingBudget.h` | File mới, định nghĩa một ngân sách bằng `struct`: tháng, ID danh mục và mức tiền. ID danh mục `-1` nghĩa là ngân sách tổng. |
| `include/data/data.h` | Thêm danh sách `Data::spendingBudget` để giữ ngân sách trong bộ nhớ và dọn danh sách khi `clearAll()` được gọi. |
| `include/service/StatisticService.h` | Khai báo kết quả `BudgetReport` và các hàm đặt, xóa, tính báo cáo ngân sách. |
| `src/service/StatisticService.cpp` | Thực hiện kiểm tra, thêm/sửa/xóa ngân sách và tính các con số thống kê. |
| `include/ui/ReportView.h` | Cho hàm `show()` nhận thêm `changed` và `message` để báo có thay đổi dữ liệu và chuyển thông báo về Dashboard. |
| `src/ui/ReportView.cpp` | Thêm mục 5 và màn hình xem, nhập, xóa ngân sách; hiển thị tên danh mục thay vì ID nội bộ. |
| `src/main.cpp` | Truyền `changed` và `message` vào ReportView để sử dụng luồng lưu dữ liệu và hiển thị thông báo sẵn có. |
| `src/service/StorageService.cpp` | Thêm phần ghi/đọc ngân sách trong file dữ liệu; nâng định dạng lưu lên v3 và vẫn hỗ trợ đọc v2. |
| `src/manager/ExpenseCategoryManager.cpp` | Dọn ngân sách liên quan khi một danh mục được xóa thành công. |
| `README.md` | Giải thích tính năng, cách dùng và ảnh hưởng của thay đổi. |

Hiểu luồng hoạt động qua một lần đặt ngân sách:

```text
Người dùng chọn tháng, danh mục và số tiền
→ ReportView nhận dữ liệu nhập
→ StatisticService kiểm tra rồi thêm/sửa Data::spendingBudget
→ ReportView đặt changed = true và chuẩn bị thông báo
→ main.cpp gọi cơ chế lưu dữ liệu có sẵn
→ StorageService ghi dữ liệu vào PFM.dat
→ Dashboard xuất hiện và hiển thị kết quả
```

Khi xem báo cáo, `buildBudgetReport()` đọc ngân sách và danh sách Expense để
tính lại kết quả. `BudgetReport` chỉ là kết quả tính toán để hiển thị, không
phải bản sao giao dịch mới.

Mức ngân sách phải lớn hơn 0, danh mục phải tồn tại nếu không chọn ngân sách tổng.
Danh sách ngân sách dùng `DataContainer` và mảng động tự cài đặt của project;
không thêm container STL như `std::vector`, `std::list` hoặc `std::map`.
Giới hạn hiện tại là 10.000 bản ghi ngân sách, tính chung tất cả các tháng.

## 5. Ảnh hưởng đến chương trình gốc và dữ liệu

Các chức năng thu/chi, ví, giao dịch định kỳ và cách tính các báo cáo cũ được giữ lại.
Phần ngân sách đọc giao dịch để thống kê, không tự sửa số tiền giao dịch hoặc số dư ví.
Tuy nhiên, có hai thay đổi hành vi cần biết:

**Lưu dữ liệu v2 → v3:** dữ liệu vẫn nằm trong `PFM.dat` dưới dạng Binary.
v3 giữ các phần dữ liệu cũ và thêm phần ngân sách ở cuối. Bản mới đọc được v2;
khi lưu, file được ghi theo v3. Code gốc chỉ đọc v2 nên không mở được file v3.
Nếu cần quay lại bản gốc, hãy giữ riêng bản sao dữ liệu v2 trước khi dùng bản mới.
Bản sao mã nguồn không thay thế cho bản sao file dữ liệu.

**Xóa danh mục:** quy tắc cũ vẫn chặn xóa danh mục đang có giao dịch hoặc quy tắc
định kỳ sử dụng. Nếu danh mục được phép xóa, ngân sách gắn với danh mục đó cũng
bị xóa để tránh giữ ID danh mục không còn tồn tại. Đổi tên danh mục vẫn giữ ngân sách
vì ngân sách liên kết bằng ID.

Ngân sách được tải lại khi mở ứng dụng. Phần đọc file kiểm tra số bản ghi, ngày,
số tiền, ID danh mục và ngân sách trùng trước khi nhận dữ liệu vào bộ nhớ.

Thư mục `tests` và cấu hình kiểm thử đã được gỡ theo yêu cầu;
không cần chúng để chạy chương trình. Cấu hình biên dịch ứng dụng trong
`CMakeLists.txt` giữ nguyên về chức năng so với bản gốc.

## 6. Biên dịch và chạy

Cần CMake và trình biên dịch hỗ trợ C++20. Trên Windows, chạy `Run-Windows.bat`,
hoặc mở terminal ở thư mục gốc dự án và dùng:

```sh
cmake -S . -B build
cmake --build build --parallel
```

File chạy trên Windows thường là `build/pfm.exe` hoặc `build/Release/pfm.exe`.
Chạy từ thư mục gốc dự án để tìm đúng thư mục âm thanh `assets` và lưu `PFM.dat`
tại đây.
