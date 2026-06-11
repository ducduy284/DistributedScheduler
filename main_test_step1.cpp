#include <iostream>
#include "common/types.h"
#include "common/protocol.h"
#include "common/json.hpp"

using json = nlohmann::json;

int main() {
    std::cout << "==================================================\n";
    std::cout << "  KIEM THU BUOC 1: KIEM TRA CAU TRUC VA GOI TIN   \n";
    std::cout << "==================================================\n\n";

    // ----------------------------------------------------------------
    // TÌNH HUỐNG 1: KIỂM TRA PHÍA GỬI (WORKER GỬI GÓI TIN ĐĂNG KÝ)
    // ----------------------------------------------------------------
    std::string register_raw_string = Protocol::create_register_msg("worker_alpha", 8);
    std::cout << "[1. Phia Gui] Chuoi JSON tao ra tu Protocol:\n  " 
              << register_raw_string << "\n\n";

    // ----------------------------------------------------------------
    // TÌNH HUỐNG 2: KIỂM TRA PHÍA NHẬN (MASTER ĐỌC VÀ PHÂN TÍCH CHUỖI)
    // ----------------------------------------------------------------
    std::cout << "[2. Phia Nhan] Master nhan duoc chuoi va bat dau phan tich...\n";
    try {
        // Thực hiện bóc tách chuỗi text thành đối tượng cấu trúc JSON
        json parsed_json = json::parse(register_raw_string);
        
        // Đọc các trường thông tin ra
        std::string message_type = parsed_json["type"];
        std::string node_id = parsed_json["worker_id"];
        int cores_count = parsed_json["cpu_cores"];
        
        // In kiểm tra
        std::cout << "  -> Loai tin nhan: " << message_type << "\n";
        std::cout << "  -> Ma Worker:     " << node_id << "\n";
        std::cout << "  -> So loi CPU:    " << cores_count << "\n";
        
        if (message_type == "REGISTER") {
            std::cout << "  => KET QUA: Phan tich dung logic dang ky!\n\n";
        }
    } catch (json::parse_error& e) {
        std::cerr << "  => KET QUA: Loi phan tich JSON: " << e.what() << "\n\n";
        return 1; // Thoát chương trình với mã lỗi
    }

    // ----------------------------------------------------------------
    // TÌNH HUỐNG 3: KIỂM TRA GÓI TIN GIAO VIỆC VÀ TRẢ KẾT QUẢ
    // ----------------------------------------------------------------
    std::string task_msg = Protocol::create_task_assign_msg(999, "PRIME_COUNT", "50000");
    std::cout << "[3. Giao viec] Tin nhan Master giao viec:\n  " << task_msg << "\n\n";

    json parsed_task = json::parse(task_msg);
    std::cout << "[4. Nhan viec] Worker nhan duoc Tac vu ID: " << parsed_task["task_id"] 
              << " de chay thuat toan: " << parsed_task["operation"] << "\n\n";

    std::cout << ">>> BUOC 1 HOAN THANH THANH CONG! KHONG CO LOI CU PHAP <<<\n";
    return 0;
}
