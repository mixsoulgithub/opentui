#include "terminal.hpp"
#include "debug.hpp"
#include <iostream>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#include <random>
#include <vector>

int main(int argc, char* argv[]) {
    // 初始化debug系统
    Debug::init(argc, argv);
    DEBUG("Matrix animation starting\n");
    
    struct termios raw = terminal::config_raw_mode();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    terminal::cursor_off();
    terminal::clear_screen();
    
    // 获取终端尺寸
    auto [width, height] = terminal::get_winsize();
    DEBUG("Terminal size: %d x %d\n", width, height);
    
    // 创建屏幕
    terminal::Screen screen(height, width);
    
    // 渐变颜色计算函数
    // 根据字符在列中的位置（0=最上面，length-1=最前面）计算颜色
    // 前面的字符更亮，后面的字符更暗，创造层次感
    auto calculate_gradient_color = [](int index, int length) -> terminal::Color {
        if (length <= 1) {
            return terminal::Color(0x00FF00, 0x000000);  // 纯绿色
        }
        
        // 计算相对位置（0.0 = 最上面/最暗, 1.0 = 最前面/最亮）
        float position = static_cast<float>(index) / static_cast<float>(length - 1);
        
        // 使用更平滑的渐变曲线
        // 前面的字符（接近1.0）应该非常亮，后面的字符（接近0.0）应该很暗
        // 使用指数函数让前面的字符更突出
        float brightness = position * position * position;  // 立方函数，让前面的字符更亮
        
        // 最前面的字符（底部）是纯绿色，最上面的字符是暗绿色
        // 亮度范围：0x00（黑色）到 0xFF（最亮绿色）
        int green_value = static_cast<int>(brightness * 255.0f);
        
        // 确保最小值不为0，让最上面的字符也能看到一点（创造拖尾效果）
        green_value = std::max(green_value, 15);  // 最小亮度为15，保持可见性
        
        // 最前面的字符应该是纯绿色（最亮）
        if (position > 0.8f) {
            green_value = 255;  // 最前面的20%字符使用最亮绿色
        }
        
        // 组合RGB颜色：只有绿色通道
        int color = (green_value << 8);  // 0x00GG00格式
        
        return terminal::Color(color, 0x000000);
    };
    
    // 可打印 ASCII 字符范围：32-126
    const int min_ascii = 32;
    const int max_ascii = 126;
    
    // 随机数生成器
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> char_dist(min_ascii, max_ascii);
    std::uniform_int_distribution<int> length_dist(5, height + 5);  // 列的长度
    
    // 为每一列维护一个字符流
    struct Column {
        std::vector<int> positions;  // 每列中字符的位置（行索引）
        std::vector<uint32_t> chars;  // 每列中字符的码点
        int length;  // 这一列的长度
        
        Column(int len, int min_char, int max_char, std::mt19937& rng) : length(len) {
            std::uniform_int_distribution<int> char_dist(min_char, max_char);
            positions.reserve(len);
            chars.reserve(len);
            // 初始化：字符从屏幕上方开始（负值表示在屏幕上方）
            for (int i = 0; i < len; ++i) {
                positions.push_back(-len + i);
                chars.push_back(char_dist(rng));  // 随机初始字符
            }
        }
    };
    
    // 为每一列创建一个 Column
    std::vector<Column> columns;
    for (int col = 0; col < width; ++col) {
        columns.emplace_back(length_dist(gen), min_ascii, max_ascii, gen);
    }
    
    // 动画循环
    char c;
    fd_set readfds;
    struct timeval timeout;
    
    // 黑色背景色
    terminal::Color black(0x000000, 0x000000);
    
    while (true) {
        // 清空屏幕（用空格填充所有位置）
        for (int row = 0; row < height; ++row) {
            for (int col = 0; col < width; ++col) {
                screen.set_char(row, col, ' ', black);
            }
        }
        
        // 更新每一列
        for (int col = 0; col < width; ++col) {
            Column& column = columns[col];
            
            // 更新字符位置（向下移动）
            for (size_t i = 0; i < column.positions.size(); ++i) {
                column.positions[i]++;
                
                // 如果字符移出屏幕底部，重新从顶部开始
                if (column.positions[i] >= height) {
                    column.positions[i] = -column.length;
                    column.chars[i] = char_dist(gen);  // 随机新字符
                }
            }
            
            // 绘制这一列中可见的字符
            for (size_t i = 0; i < column.positions.size(); ++i) {
                int pos = column.positions[i];
                if (pos >= 0 && pos < height) {
                    // 根据字符在列中的位置计算渐变颜色
                    // i越大表示在列中越靠前（越接近底部），应该更亮
                    terminal::Color char_color = calculate_gradient_color(i, column.length);
                    screen.set_char(pos, col, column.chars[i], char_color);
                }
            }
        }
        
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
                if (c == 'q' || c == 'Q')
                    break;
            }
        }
        
        // 控制帧率（约 30 FPS）
        usleep(80000);  // 约 33ms
    }
    
    terminal::clear_screen();
    terminal::cursor_on();
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &terminal::original_termios);
    
    // 清理debug系统
    DEBUG("Matrix animation ending\n");
    Debug::cleanup();
    
    return 0;
}
