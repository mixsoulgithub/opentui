#include "elevator.hpp"
#include "terminal.hpp"
#include "debug.hpp"
#include <iostream>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#include <iomanip>
#include <sstream>

using namespace elevator_sim;

// 绘制电梯系统界面
void draw_elevator_system(terminal::Screen& screen, const ElevatorSystem& system, int start_row, int start_col) {
    const auto& elevators = system.get_elevators();
    const auto& floors = system.get_floors();
    
    terminal::Color bg_color(0x000000, 0x000000);
    terminal::Color text_color(0xFFFFFF, 0x000000);
    terminal::Color header_color(0xFFFF00, 0x000000);
    terminal::Color up_color(0x00FF00, 0x000000);
    terminal::Color down_color(0xFF0000, 0x000000);
    terminal::Color idle_color(0x888888, 0x000000);
    
    // 绘制表头
    int col = start_col;
    std::string header = "Floor Wait ";
    for (char c : header) {
        screen.set_char(start_row, col++, c, header_color);
    }
    
    for (size_t i = 0; i < elevators.size(); ++i) {
        screen.set_char(start_row, col++, ' ', header_color);
        std::string elev_str = "Elev" + std::to_string(i + 1);
        for (char c : elev_str) {
            screen.set_char(start_row, col++, c, header_color);
        }
        screen.set_char(start_row, col++, ' ', header_color);
    }
    
    // 绘制分隔线
    int sep_row = start_row + 1;
    col = start_col;
    for (int i = 0; i < 50; ++i) {
        screen.set_char(sep_row, col++, 0x2500, text_color);  // ─
    }
    
    // 绘制每一层（从20层到1层）
    for (int floor_idx = 20; floor_idx >= 1; --floor_idx) {
        int row = start_row + 2 + (20 - floor_idx);
        col = start_col;
        
        // 楼层号
        std::string floor_str = std::to_string(floor_idx);
        if (floor_idx < 10) {
            screen.set_char(row, col++, "0", text_color);
            screen.set_char(row, col++, floor_str[0], text_color);
        } else {
            screen.set_char(row, col++, floor_str[0], text_color);
            screen.set_char(row, col++, floor_str[1], text_color);
        }
        screen.set_char(row, col++, 'F', text_color);
        screen.set_char(row, col++, ' ', text_color);
        
        // 等待队列（显示方向和人数）
        const Floor& floor = floors[floor_idx - 1];
        int up_count = floor.up_queue_size();
        int down_count = floor.down_queue_size();
        
        if (up_count > 0 && down_count > 0) {
            screen.set_char(row, col++, 0x2191, up_color);  // ↑
            std::string up_str = std::to_string(up_count);
            for (char c : up_str) {
                screen.set_char(row, col++, c, up_color);
            }
            screen.set_char(row, col++, 0x2193, down_color);  // ↓
            std::string down_str = std::to_string(down_count);
            for (char c : down_str) {
                screen.set_char(row, col++, c, down_color);
            }
        } else if (up_count > 0) {
            screen.set_char(row, col++, 0x2191, up_color);  // ↑
            std::string up_str = std::to_string(up_count);
            for (char c : up_str) {
                screen.set_char(row, col++, c, up_color);
            }
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, ' ', text_color);
        } else if (down_count > 0) {
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, 0x2193, down_color);  // ↓
            std::string down_str = std::to_string(down_count);
            for (char c : down_str) {
                screen.set_char(row, col++, c, down_color);
            }
        } else {
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, ' ', text_color);
            screen.set_char(row, col++, ' ', text_color);
        }
        screen.set_char(row, col++, ' ', text_color);
        
        // 每部电梯的状态（固定宽度：5列，包括空格）
        for (size_t i = 0; i < elevators.size(); ++i) {
            const Elevator& e = elevators[i];
            
            if (e.current_floor() == floor_idx) {
                // 显示电梯方向和乘客数
                uint32_t dir_char;
                terminal::Color dir_color;
                
                if (e.is_stopped()) {
                    dir_char = 0x25CB;  // ○
                    dir_color = idle_color;
                } else if (e.direction() == Direction::UP) {
                    dir_char = 0x25B2;  // ▲
                    dir_color = up_color;
                } else if (e.direction() == Direction::DOWN) {
                    dir_char = 0x25BC;  // ▼
                    dir_color = down_color;
                } else {
                    dir_char = 0x25CF;  // ● 停靠中
                    dir_color = idle_color;
                }
                
                screen.set_char(row, col++, ' ', text_color);
                screen.set_char(row, col++, dir_char, dir_color);
                
                // 显示乘客数（固定格式：[N] 或 [NN]，最多2位数）
                int passengers = e.passenger_count();
                    // DEBUG("excute here 0 \n");
                if (passengers > 0) {
                    DEBUG("excute here \n");
                    screen.set_char(row, col++, '[', text_color);
                    std::string p_str = std::to_string(passengers);
                    // 确保乘客数显示不超过2位
                    if (p_str.size() > 2) p_str = "99";
                    for (char c : p_str) {
                        screen.set_char(row, col++, c, text_color);
                    }
                    screen.set_char(row, col++, ']', text_color);
                    // 如果只有1位数，补充空格对齐
                    if (p_str.size() == 1) {
                        screen.set_char(row, col++, ' ', text_color);
                    }
                } else {
                    // 没有乘客时显示4个空格对齐
                    screen.set_char(row, col++, ' ', text_color);
                    screen.set_char(row, col++, ' ', text_color);
                    screen.set_char(row, col++, ' ', text_color);
                    screen.set_char(row, col++, ' ', text_color);
                }
            } else {
                // 空位置：固定5个空格
                screen.set_char(row, col++, ' ', text_color);
                screen.set_char(row, col++, ' ', text_color);
                screen.set_char(row, col++, ' ', text_color);
                screen.set_char(row, col++, ' ', text_color);
                screen.set_char(row, col++, ' ', text_color);
            }
        }
    }
}

// 绘制统计信息
void draw_statistics(terminal::Screen& screen, const ElevatorSystem& system, int row, int col) {
    terminal::Color text_color(0xFFFFFF, 0x000000);
    
    std::ostringstream oss;
    oss << "Stats: Total Wait Time: " << system.total_wait_time()
        << ", Served: " << system.total_served();
    
    std::string stat_str = oss.str();
    for (size_t i = 0; i < stat_str.size() && col + static_cast<int>(i) < screen.cols(); ++i) {
        screen.set_char(row, col + static_cast<int>(i), stat_str[i], text_color);
    }
}

// 绘制控制提示
void draw_controls(terminal::Screen& screen, int row, int col) {
    terminal::Color text_color(0xCCCCCC, 0x000000);
    
    std::string controls = "Controls: SPACE=Step, P=Pause/Resume, Q=Quit";
    for (size_t i = 0; i < controls.size() && col + static_cast<int>(i) < screen.cols(); ++i) {
        screen.set_char(row, col + static_cast<int>(i), controls[i], text_color);
    }
}

int main(int argc, char* argv[]) {
    // 初始化debug系统
    Debug::init(argc, argv);
    DEBUG("Elevator simulation starting\n");
    
    struct termios raw = terminal::config_raw_mode();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    terminal::cursor_off();
    terminal::clear_screen();
    
    // 获取终端尺寸
    auto [width, height] = terminal::get_winsize();
    DEBUG("Terminal size: %d x %d\n", width, height);
    
    // 创建屏幕
    terminal::Screen screen(height, width);
    
    // 创建电梯系统
    ElevatorSystem system;
    
    // 控制状态
    enum class Mode {
        AUTO,      // 自动运行
        STEP,      // 步进模式
        PAUSED     // 暂停
    };
    Mode mode = Mode::AUTO;
    
    terminal::Color bg_color(0x000000, 0x000000);
    
    // 主循环
    char c;
    fd_set readfds;
    struct timeval timeout;
    
    while (true) {
        // 清空屏幕
        for (int row = 0; row < height; ++row) {
            for (int col = 0; col < width; ++col) {
                screen.set_char(row, col, ' ', bg_color);
            }
        }
        
        // 更新系统（AUTO模式自动更新，STEP模式只在按空格时更新）
        if (mode == Mode::AUTO) {
            system.update();
        }
        // STEP模式在按空格时已经更新过了，这里不再更新
        
        // 绘制界面
        draw_elevator_system(screen, system, 0, 0);
        draw_statistics(screen, system, 23, 0);
        draw_controls(screen, 24, 0);
        
        // 渲染屏幕
        std::cout << "\033[H";  // 移动光标到左上角
        screen.render();
        
        // 检查输入（非阻塞）
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        timeout.tv_sec = 0;
        timeout.tv_usec = 0;
        
        if (select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &timeout) > 0) {
            if (read(STDIN_FILENO, &c, 1) == 1) {
                if (c == 'q' || c == 'Q') {
                    break;
                } else if (c == 'p' || c == 'P') {
                    // 切换暂停状态
                    if (mode == Mode::PAUSED) {
                        mode = Mode::AUTO;
                    } else {
                        mode = Mode::PAUSED;
                    }
                } else if (c == ' ') {
                    // 步进模式
                    if (mode == Mode::STEP) {
                        // 执行一步
                        system.update();
                    } else {
                        mode = Mode::STEP;
                        // 进入步进模式时立即执行一步
                        system.update();
                    }
                }
            }
        }
        
        // 控制帧率（统一帧率，避免速度不一致）
        if (mode == Mode::AUTO) {
            usleep(200000);  // 200ms，约5 FPS（适合电梯移动速度）
        } else {
            // STEP和PAUSED模式：使用较短的sleep以便快速响应按键
            usleep(50000);  // 50ms，快速响应按键输入
        }
    }
    
    terminal::clear_screen();
    terminal::cursor_on();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &terminal::original_termios);
    
    DEBUG("Elevator simulation ending\n");
    Debug::cleanup();
    
    return 0;
}
