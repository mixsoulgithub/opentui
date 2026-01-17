#include "terminal.hpp"
#include <iostream>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

int main() {
    struct termios raw = terminal::config_raw_mode();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    terminal::cursor_off();
    terminal::clear_screen();
    
    // 获取终端尺寸（暂时未使用，保留用于未来扩展）
    // auto [width, height] = terminal::get_winsize();
    
    // 创建屏幕（8行8列，每列2个字符宽度，所以需要16列）
    const int board_size = 8;
    const int cols_per_square = 2;  // 每个格子2个字符宽度（字符+空格）
    int screen_cols = board_size * cols_per_square;
    int screen_rows = board_size;
    
    terminal::Screen screen(screen_rows, screen_cols);
    
    // 定义颜色
    terminal::Color dark_square(0x000000, 0x4C2B20);
    terminal::Color light_square(0x000000, 0xAF804F);
    
    // 定义棋子（Unicode码点）
    // 白棋：♖ ♘ ♗ ♕ ♔ ♗ ♘ ♖ (车马象后王象马车)
    //        ♙ ♙ ♙ ♙ ♙ ♙ ♙ ♙ (兵)
    // 黑棋：♜ ♞ ♝ ♛ ♚ ♝ ♞ ♜ (车马象后王象马车)
    //        ♟ ♟ ♟ ♟ ♟ ♟ ♟ ♟ (兵)
    std::vector<uint32_t> line1_cps = {0x2656, ' ', 0x2658, ' ', 0x2657, ' ', 0x2655, ' ', 
                                       0x2654, ' ', 0x2657, ' ', 0x2658, ' ', 0x2656, ' '};  // 白棋第一行
    std::vector<uint32_t> line2_cps = {0x2659, ' ', 0x2659, ' ', 0x2659, ' ', 0x2659, ' ', 
                                       0x2659, ' ', 0x2659, ' ', 0x2659, ' ', 0x2659, ' '};  // 白棋第二行
    std::vector<uint32_t> line3_6_cps(screen_cols, ' ');  // 空行
    std::vector<uint32_t> line7_cps = {0x265F, ' ', 0x265F, ' ', 0x265F, ' ', 0x265F, ' ', 
                                       0x265F, ' ', 0x265F, ' ', 0x265F, ' ', 0x265F, ' '};  // 黑棋第二行
    std::vector<uint32_t> line8_cps = {0x265C, ' ', 0x265E, ' ', 0x265D, ' ', 0x265B, ' ', 
                                       0x265A, ' ', 0x265D, ' ', 0x265E, ' ', 0x265C, ' '};  // 黑棋第一行
    
    // 定义颜色模式（每4个格子为一个模式：深深浅浅）
    std::vector<terminal::Color> colors1;  // 深深浅浅
    std::vector<terminal::Color> colors2;  // 浅浅深深
    for (int i = 0; i < 4; i++) {
        colors1.push_back(dark_square);
        colors1.push_back(dark_square);
        colors1.push_back(light_square);
        colors1.push_back(light_square);
        
        colors2.push_back(light_square);
        colors2.push_back(light_square);
        colors2.push_back(dark_square);
        colors2.push_back(dark_square);
    }
    
    // 设置棋盘
    screen.set_row(0, line8_cps, colors1);  // 黑棋第一行（从下往上数）
    screen.set_row(1, line7_cps, colors2);  // 黑棋第二行
    screen.set_row(2, line3_6_cps, colors1);
    screen.set_row(3, line3_6_cps, colors2);
    screen.set_row(4, line3_6_cps, colors1);
    screen.set_row(5, line3_6_cps, colors2);
    screen.set_row(6, line2_cps, colors1);  // 白棋第二行
    screen.set_row(7, line1_cps, colors2);  // 白棋第一行
    
    // 渲染屏幕
    screen.render();
    
    // 等待用户输入'q'退出
    char c;
    fd_set readfds;
    while (true) {
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, nullptr);
        if (read(STDIN_FILENO, &c, 1) == 1) {
            if (c == 'q')
                break;
        }
    }
    
    terminal::clear_screen();
    terminal::cursor_on();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &terminal::original_termios);
    return 0;
}
