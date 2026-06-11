#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <chrono>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "../common/json.hpp"
#include "../common/types.h"
#include "../common/protocol.h"

using json = nlohmann::json;

struct MasterWorkerInfo {
    int socket_fd;
    bool alive;
    int current_load;
    std::chrono::steady_clock::time_point last_heartbeat;
};

class DistributedMaster {
private:
    std::unordered_map<std::string, MasterWorkerInfo> worker_table;
    std::vector<Task> task_pool; // Lưu trữ tổng thể các task để theo dõi trạng thái
    std::queue<int> ready_queue; // Chỉ lưu ID của các task đang READY
    
    std::mutex state_mutex;
    int server_fd;
    bool is_running = true;

public:
    DistributedMaster() {
        // Nạp các task vào Pool tổng
        task_pool.push_back({101, "PRIME_COUNT", "2000000", TaskStatus::READY});
        task_pool.push_back({102, "MONTE_CARLO_PI", "50000000", TaskStatus::READY});
        task_pool.push_back({103, "PRIME_COUNT", "3000000", TaskStatus::READY});
        
        // Đẩy ID vào hàng đợi lập lịch
        ready_queue.push(101);
        ready_queue.push(102);
        ready_queue.push(103);
        std::cout << "[MASTER] Da nap 3 tac vu vao he thong.\n";
    }

    // LUỒNG 1: Xử lý mạng (Nhận REGISTER, HEARTBEAT, TASK_RESULT)
    void network_listener_thread() {
        while (is_running) {
            sockaddr_in address;
            int addrlen = sizeof(address);
            int client_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen);
            if (client_socket < 0) {
                if (!is_running) break;
                continue;
            }

            char buffer[1024] = {0};
            int bytes_read = read(client_socket, buffer, 1024);
            if (bytes_read > 0) {
                try {
                    json msg = json::parse(buffer);
                    std::string msg_type = msg["type"];
                    std::string w_id = msg["worker_id"];

                    std::lock_guard<std::mutex> lock(state_mutex);

                    if (msg_type == "REGISTER") {
                        worker_table[w_id] = {client_socket, true, 0, std::chrono::steady_clock::now()};
                        std::cout << "[LUONG 1] Worker '" << w_id << "' dang ky thanh cong.\n";
                    } 
                    else if (msg_type == "HEARTBEAT") {
                        if (worker_table.find(w_id) != worker_table.end()) {
                            worker_table[w_id].last_heartbeat = std::chrono::steady_clock::now();
                            worker_table[w_id].alive = true;
                        }
                        close(client_socket); // Đóng nhanh socket nhịp tim
                    }
                    else if (msg_type == "TASK_RESULT") {
                        int t_id = msg["task_id"];
                        std::string output = msg["output"];
                        
                        std::cout << "\n[LUONG 1] >>> NHAN KET QUA tu '" << w_id 
                                  << "' | Task ID: " << t_id << " | Ket qua: " << output << "\n";
                        
                        // Cập nhật trạng thái Task trong Pool thành COMPLETED
                        for (auto& task : task_pool) {
                            if (task.task_id == t_id) {
                                task.status = TaskStatus::COMPLETED;
                                task.result_output = output;
                                break;
                            }
                        }
                        // Giảm tải cho Worker
                        if (worker_table.find(w_id) != worker_table.end()) {
                            worker_table[w_id].current_load = std::max(0, worker_table[w_id].current_load - 1);
                        }
                        close(client_socket);
                    }
                } catch (...) {
                    close(client_socket);
                }
            }
        }
    }

    // LUỒNG 2: Giám sát sập lỗi (Failure Detector)
    void failure_detector_thread() {
        while (is_running) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            std::lock_guard<std::mutex> lock(state_mutex);
            auto now = std::chrono::steady_clock::now();

            for (auto& [id, worker] : worker_table) {
                if (worker.alive) {
                    auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - worker.last_heartbeat).count();
                    if (duration > 6) { // Quá 6 giây không thấy nhịp tim
                        worker.alive = false;
                        std::cout << "\n[LUONG 2 CẢNH BÁO] !!! PHÁT HIỆN WORKER '" << id << "' ĐÃ SẬP NGUỒN !!!\n";
                        handle_worker_failure(id);
                    }
                }
            }
        }
    }

    // CƠ CHẾ KHÔI PHỤC LỖI (FAILURE RECOVERY)
    void handle_worker_failure(const std::string& failed_worker_id) {
        std::cout << "[RECOVERY] Dang tien hanh quet va thu hoi cac tac vu cua '" << failed_worker_id << "'...\n";
        for (auto& task : task_pool) {
            // Nếu tác vụ đang giao cho worker chết này gánh mà chưa COMPLETED
            if (task.assigned_worker == failed_worker_id && task.status == TaskStatus::RUNNING) {
                task.status = TaskStatus::READY;
                task.assigned_worker = "";
                ready_queue.push(task.task_id); // Đẩy ngược lại vào hàng đợi để lập lịch lại
                std::cout << "[RECOVERY] -> Da cuu Task ID: " << task.task_id << " ve hang doi cho!\n";
            }
        }
    }

    // LUỒNG 3: Bộ lập lịch giao việc (Scheduler)
    void scheduler_thread(std::string policy) {
        std::cout << "[LUONG 3] Bo lap lich chay voi: " << policy << "\n";
        while (is_running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            std::lock_guard<std::mutex> lock(state_mutex);
            
            if (ready_queue.empty()) continue;

            std::string best_worker_id = "";
            int min_load = 9999;
            for (auto& [id, worker] : worker_table) {
                if (worker.alive && worker.current_load < min_load) {
                    min_load = worker.current_load;
                    best_worker_id = id;
                }
            }

            if (!best_worker_id.empty()) {
                int next_task_id = ready_queue.front();
                ready_queue.pop();

                for (auto& task : task_pool) {
                    if (task.task_id == next_task_id) {
                        task.status = TaskStatus::RUNNING;
                        task.assigned_worker = best_worker_id;
                        
                        std::string assign_msg = Protocol::create_task_assign_msg(task.task_id, task.operation, task.input_data);
                        send(worker_table[best_worker_id].socket_fd, assign_msg.c_str(), assign_msg.length(), 0);
                        
                        worker_table[best_worker_id].current_load++;
                        std::cout << "[LUONG 3] Giao Task " << task.task_id << " cho '" << best_worker_id << "'\n";
                        break;
                    }
                }
            }
        }
    }

    bool init_network(int port) {
        server_fd = socket(AF_INET, SOCK_STREAM, 0);
        int opt = 1;
        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        sockaddr_in address;
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port);
        if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) return false;
        if (listen(server_fd, 10) < 0) return false;
        return true;
    }

    void shutdown() { is_running = false; close(server_fd); }
};

int main() {
    DistributedMaster master;
    if (!master.init_network(8080)) return 1;

    std::thread t1(&DistributedMaster::network_listener_thread, &master);
    std::thread t2(&DistributedMaster::failure_detector_thread, &master);
    std::thread t3(&DistributedMaster::scheduler_thread, &master, "LEAST_LOADED");

    // Cho phép chạy trong 60 giây để làm thí nghiệm thoải mái
    std::this_thread::sleep_for(std::chrono::seconds(60));
    master.shutdown();
    t1.join(); t2.join(); t3.join();
    return 0;
}
