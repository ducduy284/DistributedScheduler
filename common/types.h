#ifndef TYPES_H
#define TYPES_H

#include <string>

// Định nghĩa các trạng thái của một tác vụ trong hệ thống điều phối
enum class TaskStatus {
    READY,      // Tác vụ mới tạo, đang nằm trong hàng đợi chờ phân phối
    RUNNING,    // Tác vụ đã được giao cho một Worker và đang tính toán
    COMPLETED,  // Tác vụ đã chạy xong và có kết quả trả về hợp lệ
    FAILED      // Tác vụ bị lỗi hoặc Worker giữ nó bị sập giữa chừng
};

// Cấu trúc dữ liệu đầy đủ của một Tác vụ (Task)
struct Task {
    int task_id;                 // Mã số định danh duy nhất cho tác vụ (ví dụ: 101, 102...)
    std::string operation;       // Tên thuật toán cần xử lý ("PRIME_COUNT" hoặc "MONTE_CARLO_PI")
    std::string input_data;      // Dữ liệu đầu vào dạng chuỗi (ví dụ: "1000000")
    TaskStatus status = TaskStatus::READY; // Trạng thái mặc định ban đầu là READY
    std::string assigned_worker = "";      // Tên ID của Worker đang nhận việc này (mặc định rỗng)
    std::string result_output = "";        // Chuỗi chứa kết quả sau khi tính xong
};

#endif // TYPES_H
