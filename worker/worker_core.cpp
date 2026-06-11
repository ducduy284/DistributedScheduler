#include <iostream>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <thread>
#include <chrono>
#include "../common/json.hpp"
#include "../common/protocol.h"

using json = nlohmann::json;

// ============================================================================
// CẤU HÌNH HỆ THỐNG WORKER
// ============================================================================
const std::string MASTER_IP = "127.0.0.1";
const int MASTER_PORT = 8080;
const std::string WORKER_ID = "worker_alpha"; // Bạn có thể đổi tên thành worker_beta, worker_gamma... khi test nhiều node

// ============================================================================
// CÁC THUẬT TOÁN TÍNH TOÁN LÕI (CORE CPU-INTENSIVE TASKS)
// ============================================================================

// Tác vụ A: Đếm số nguyên tố (Sử dụng phép chia thử thô để vắt kiệt CPU)
int execute_prime_count(int n) {
    int count = 0;
    for (int i = 2; i <= n; ++i) {
        bool is_prime = true;
        for (int j = 2; j * j <= i; ++j) {
            if (i % j == 0) { 
                is_prime = false; 
                break; 
            }
        }
        if (is_prime) count++;
    }
    return count;
}

// Tác vụ C: Ước lượng số Pi bằng phương pháp hình học Monte Carlo
double execute_monte_carlo(long samples) {
    long inside_circle = 0;
    // Sử dụng bộ sinh số ngẫu nhiên an toàn cho đa luồng (thread-safe)
    unsigned int seed = time(NULL) ^ (getpid() << 16);
    
    for (long i = 0; i < samples; ++i) {
        double x = (double)rand_r(&seed) / RAND_MAX;
        double y = (double)rand_r(&seed) / RAND_MAX;
        if (x * x + y * y <= 1.0) {
            inside_circle++;
        }
    }
    return 4.0 * inside_circle / samples;
}

// ============================================================================
// LUỒNG PHỤ: TỰ ĐỘNG GỬI NHỊP TIM ĐỊNH KỲ (HEARTBEAT THREAD)
// ============================================================================
void heartbeat_sender_thread(bool* running) {
    std::cout << "[LUONG PHU] Bo gui nhip tim định ky (2s/lan) da kich hoat.\n";
    
    while (*running) {
        // Luồng ngủ đúng 2 giây theo thiết kế yêu cầu số 6
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (!*running) break;

        // Tạo một Socket ngắn hạn để bắn gói tin Heartbeat rồi ngắt luôn
        int hb_sock = socket(AF_INET, SOCK_STREAM, 0);
        if (hb_sock < 0) continue;

        sockaddr_in serv_addr;
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(MASTER_PORT);
        inet_pton(AF_INET, MASTER_IP.c_str(), &serv_addr.sin_addr);

        // Tiến hành kết nối nhanh và gửi tín hiệu báo sống
        if (connect(hb_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) >= 0) {
            std::string hb_msg = Protocol::create_heartbeat_msg(WORKER_ID);
            send(hb_sock, hb_msg.c_str(), hb_msg.length(), 0);
            std::cout << "[LUONG PHU] ---> Da gui HEARTBEAT len Master.\n";
        }
        close(hb_sock); 
    }
    std::cout << "[LUONG PHU] Da dung luong nhip tim.\n";
}

// ============================================================================
// LUỒNG CHÍNH: KẾT NỐI, ĐĂNG KÝ, NHẬN VIỆC VÀ TRẢ KẾT QUẢ
// ============================================================================
int main() {
    std::cout << "==================================================\n";
    std::cout << "      WORKER NODE HOAN THIEN - PRODUCTION READY   \n";
    std::cout << "==================================================\n\n";

    // ------------------------------------------------------------------------
    // BƯỚC 1: KẾT NỐI VÀ GỬI ĐĂNG KÝ (REGISTER) BAN ĐẦU
    // ------------------------------------------------------------------------
    int main_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (main_sock < 0) {
        std::cerr << "[LUONG CHINH] Khong the khoi tao socket!\n";
        return 1;
    }

    sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(MASTER_PORT);
    if (inet_pton(AF_INET, MASTER_IP.c_str(), &serv_addr.sin_addr) <= 0) {
        std::cerr << "[LUONG CHINH] Dia chi IP Master khong hop le!\n";
        return 1;
    }

    std::cout << "[LUONG CHINH] Dang ket noi dang ky toi Master tai " << MASTER_IP << ":" << MASTER_PORT << "...\n";
    if (connect(main_sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cerr << "[LUONG CHINH] Ket noi den Master THAT BAI! Chắc chắn rằng Master dang chay.\n";
        return 1;
    }

    // Đóng gói chuỗi JSON REGISTER
    std::string reg_msg = Protocol::create_register_msg(WORKER_ID, 4); // Giả lập máy có 4 Cores
    send(main_sock, reg_msg.c_str(), reg_msg.length(), 0);
    std::cout << "[LUONG CHINH] Dang ky id '" << WORKER_ID << "' vao he thong thanh cong!\n\n";

    // ------------------------------------------------------------------------
    // BƯỚC 2: KÍCH HOẠT LUỒNG NHỊP TIM CHẠY SONG SONG TRONG NỀN
    // ------------------------------------------------------------------------
    bool worker_running = true;
    std::thread hb_thread(heartbeat_sender_thread, &worker_running);

    // ------------------------------------------------------------------------
    // BƯỚC 3: VÒNG LẶP TREO MÁY CHỜ VIỆC & XỬ LÝ TRẢ KẾT QUẢ (TASK_RESULT)
    // ------------------------------------------------------------------------
    std::cout << "[LUONG CHINH] Dang treo socket cho Master phan phoi viec...\n";
    char buffer[1024] = {0};
    
    while (worker_running) {
        // Hàm read() chặn luồng chính cho tới khi Master send() dữ liệu qua ống dẫn mạng
        int bytes_read = read(main_sock, buffer, 1024);
        
        if (bytes_read <= 0) {
            std::cout << "[LUONG CHINH] Ngat ket noi mang hoac Master chu dong dong luong.\n";
            break;
        }

        buffer[bytes_read] = '\0';
        std::cout << "\n--------------------------------------------------\n";
        std::cout << "[LUONG CHINH] !*! NHAN LENH GIAO VIEC TU MASTER !*!\n";
        std::cout << "Noi dung tin nhan: " << buffer << "\n";

        try {
            // Bóc tách cú pháp JSON của Tác vụ nhận được
            json task_json = json::parse(buffer);
            int task_id = task_json["task_id"];
            std::string operation = task_json["operation"];
            std::string input_str = task_json["input"];

            std::string result_str = "";

            // Phân nhánh tính toán dựa vào loại tác vụ
            if (operation == "PRIME_COUNT") {
                int n = std::stoi(input_str);
                std::cout << " -> Thuc hien: Dem so nguyen to <= " << n << "\n";
                int res = execute_prime_count(n);
                result_str = std::to_string(res);
            } 
            else if (operation == "MONTE_CARLO_PI") {
                long samples = std::stol(input_str);
                std::cout << " -> Thuc hien: Uoc luong Pi voi " << samples << " mau ngau nhien\n";
                double res = execute_monte_carlo(samples);
                result_str = std::to_string(res);
            } else {
                result_str = "ERROR_UNKNOWN_OPERATION";
            }

            std::cout << " -> Xong! Kêt qua thuat toan = " << result_str << "\n";

            // GỬI TIN NHẮN KẾT QUẢ (TASK_RESULT) VỀ CHO MASTER
            int res_sock = socket(AF_INET, SOCK_STREAM, 0);
            sockaddr_in res_addr;
            res_addr.sin_family = AF_INET;
            res_addr.sin_port = htons(MASTER_PORT);
            inet_pton(AF_INET, MASTER_IP.c_str(), &res_addr.sin_addr);

            if (connect(res_sock, (struct sockaddr*)&res_addr, sizeof(res_addr)) >= 0) {
                // Tạo chuỗi JSON TASK_RESULT từ lớp tiện ích Protocol
                std::string result_msg = Protocol::create_result_msg(task_id, WORKER_ID, result_str);
                send(res_sock, result_msg.c_str(), result_msg.length(), 0);
                std::cout << "[LUONG CHINH] ---> Da tra KET QUA Task " << task_id << " an toan ve Master.\n";
            } else {
                std::cerr << "[LUONG CHINH] !!! Loi: Khong the ket noi den Master de tra ket qua !!!\n";
            }
            close(res_sock); // Đóng socket trả kết quả ngay sau khi gửi xong
            std::cout << "--------------------------------------------------\n\n";

        } catch (std::exception& e) {
            std::cerr << "[LUONG CHINH] Loi nghiem trong khi xu ly bieu thuc: " << e.what() << "\n";
        }
    }

    // ------------------------------------------------------------------------
    // DỌN DẸP VÀ GIẢI PHÓNG HỆ THỐNG KHI TẮT
    // ------------------------------------------------------------------------
    worker_running = false;
    if (hb_thread.joinable()) {
        hb_thread.join(); // Chờ luồng nhịp tim tắt hoàn toàn
    }
    close(main_sock);
    std::cout << "[WORKER] Chuong trinh da dung han an toan.\n";
    return 0;
}

