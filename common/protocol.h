#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <string>
#include "json.hpp" // Đường dẫn tương đối vì file này nằm cùng thư mục với json.hpp

// Sử dụng namespace của nlohmann để viết code ngắn gọn hơn
using json = nlohmann::json;

class Protocol {
public:
    // Hàm 1: Dành cho Worker khi vừa khởi động, cần báo danh với Master
    // Trả về chuỗi dạng: {"type":"REGISTER","worker_id":"worker_01","cpu_cores":4}
    static std::string create_register_msg(const std::string& worker_id, int cores) {
        json j;
        j["type"] = "REGISTER";
        j["worker_id"] = worker_id;
        j["cpu_cores"] = cores;
        return j.dump(); // Hàm dump() chuyển đổi cấu trúc JSON thành một chuỗi std::string liền mạch
    }

    // Hàm 2: Dành cho Worker gửi định kỳ để báo mình còn sống (Heartbeat)
    // Trả về chuỗi dạng: {"type":"HEARTBEAT","worker_id":"worker_01"}
    static std::string create_heartbeat_msg(const std::string& worker_id) {
        json j;
        j["type"] = "HEARTBEAT";
        j["worker_id"] = worker_id;
        return j.dump();
    }

    // Hàm 3: Dành cho Master khi muốn ép một tác vụ xuống cho Worker làm
    // Trả về chuỗi dạng: {"type":"TASK_ASSIGN","task_id":101,"operation":"PRIME_COUNT","input":"5000"}
    static std::string create_task_assign_msg(int task_id, const std::string& op, const std::string& input) {
        json j;
        j["type"] = "TASK_ASSIGN";
        j["task_id"] = task_id;
        j["operation"] = op;
        j["input"] = input;
        return j.dump();
    }

    // Hàm 4: Dành cho Worker sau khi tính toán xong, trả kết quả về cho Master
    // Trả về chuỗi dạng: {"type":"TASK_RESULT","task_id":101,"worker_id":"worker_01","status":"SUCCESS","output":"357"}
    static std::string create_result_msg(int task_id, const std::string& worker_id, const std::string& output) {
        json j;
        j["type"] = "TASK_RESULT";
        j["task_id"] = task_id;
        j["worker_id"] = worker_id;
        j["status"] = "SUCCESS";
        j["output"] = output;
        return j.dump();
    }
};

#endif // PROTOCOL_H
