#pragma once
#include "debug.hpp"
#include <stdexcept>
#include <vector>
#include <queue>
#include <algorithm>
#include <random>
#include <cstdint>

namespace elevator_sim {

// 方向枚举
enum class Direction {
    UP = 1,
    DOWN = -1,
    IDLE = 0
};

// 乘客请求
struct PassengerRequest {
    int from_floor;      // 起始楼层
    int to_floor;        // 目标楼层
    Direction direction; // 请求方向
    int wait_time;       // 等待时间（帧数）
    
    PassengerRequest(int from, int to) 
        : from_floor(from), to_floor(to) {
        direction = (to > from) ? Direction::UP : Direction::DOWN;
        wait_time = 0;
    }
};

// 楼层类：管理每层的等待队列
class Floor {
private:
    int floor_num_;
    std::vector<PassengerRequest> up_queue_;    // 向上等待队列
    std::vector<PassengerRequest> down_queue_;  // 向下等待队列
    
public:
    Floor(int floor_num) : floor_num_(floor_num) {}
    
    int floor_num() const { return floor_num_; }
    
    void add_request(const PassengerRequest& req) {
        if (req.direction == Direction::UP) {
            up_queue_.emplace_back(req);
        } else {
            down_queue_.emplace_back(req);
        }
    }
    
    bool has_up_request() const { return !up_queue_.empty(); }
    bool has_down_request() const { return !down_queue_.empty(); }
    
    PassengerRequest pop_up_request() {
        PassengerRequest req = up_queue_.front();
        up_queue_.erase(up_queue_.begin());
        return req;
    }
    
    PassengerRequest pop_down_request() {
        PassengerRequest req = down_queue_.front();
        down_queue_.erase(down_queue_.begin());
        return req;
    }
    
    int up_queue_size() const { return up_queue_.size(); }
    int down_queue_size() const { return down_queue_.size(); }
    
    void increment_wait_time() {
        // 增加所有等待乘客的等待时间
        for(auto p: up_queue_){
            p.wait_time++;
        } 
        for(auto p:down_queue_){
            p.wait_time++;
        }
    }
};

// 电梯类
class Elevator {
private:
    int id_;
    int current_floor_;           // 当前位置（1-20）
    std::vector<int> target_floors_;  // 目标楼层列表（按优先级排序）
    std::vector<PassengerRequest> passengers_;  // 内部乘客
    int capacity_;                // 容量
    int stop_timer_;              // 停靠计时器（剩余停靠帧数）
    
public:
    Direction direction_;         // 当前方向
    Elevator(int id, int initial_floor = 1, int capacity = 10)
        : id_(id), current_floor_(initial_floor),
          capacity_(capacity), stop_timer_(4), direction_(Direction::IDLE) {}
    
    int id() const { return id_; }
    int current_floor() const { return current_floor_; }
    Direction direction() const { return direction_; }
    int passenger_count() const { return passengers_.size(); }
    int capacity() const { return capacity_; }
    bool is_stopped() const { return stop_timer_ > 0; }
    
    // 添加目标楼层
    void add_target(int floor) {
        if (std::find(target_floors_.begin(), target_floors_.end(), floor) == target_floors_.end()) {
            target_floors_.push_back(floor);
            // 根据当前方向和位置排序
            sort_targets();
        }
    }
    
    // 根据LOOK算法排序目标楼层
    void sort_targets() {
        if (target_floors_.empty()) {
            direction_ = Direction::IDLE;
            return;
        }
        
        if (direction_ == Direction::IDLE) {
            // 确定初始方向：选择最近的目标
            int nearest = *std::min_element(target_floors_.begin(), target_floors_.end(),
                [this](int a, int b) {
                    return std::abs(a - current_floor_) < std::abs(b - current_floor_);
                });
            direction_ = (nearest > current_floor_) ? Direction::UP : Direction::DOWN;
        }
        
        // LOOK算法：在当前方向上优先处理同方向的请求
        std::sort(target_floors_.begin(), target_floors_.end(),
            [this](int a, int b) {
                bool a_same_dir = (direction_ == Direction::UP && a >= current_floor_) ||
                                 (direction_ == Direction::DOWN && a <= current_floor_);
                bool b_same_dir = (direction_ == Direction::UP && b >= current_floor_) ||
                                 (direction_ == Direction::DOWN && b <= current_floor_);
                
                if (a_same_dir && !b_same_dir) return true;
                if (!a_same_dir && b_same_dir) return false;
                
                if (direction_ == Direction::UP) {
                    return a < b;  // 向上时，楼层小的优先
                } else {
                    return a > b;  // 向下时，楼层大的优先
                }
            });
    }
    
    // 更新电梯状态（每帧调用）
    void update() {
        if (stop_timer_ > 0) {
            stop_timer_--;
            return;
        }
        
        // 移除已到达的目标楼层
        target_floors_.erase(std::remove(target_floors_.begin(),target_floors_.end(),
    current_floor_), target_floors_.end()); 
        
        // 移除到达目标楼层的乘客
        passengers_.erase(
            std::remove_if(passengers_.begin(), passengers_.end(),
                [this](const PassengerRequest& p) { return p.to_floor == current_floor_; }),
            passengers_.end()
        );
        
        // 重新排序目标
        sort_targets();
        
        // 如果没有目标，停止
        if (target_floors_.empty()) {
            direction_ = Direction::IDLE;
            return;
        }
        
        // 移动到下一个目标
        // int next_target = target_floors_[0];
        // if (next_target > current_floor_) {
        //     current_floor_++;
        //     direction_ = Direction::UP;
        // } else if (next_target < current_floor_) {
        //     current_floor_--;
        //     direction_ = Direction::DOWN;
        // } else {
        //     // 到达目标楼层，开始停靠
        //     stop_timer_ = 4;  // 停靠4帧
        // }
        int next_target = target_floors_[0];
        if (next_target > current_floor_) {
            current_floor_++;
            direction_ = Direction::UP;
        bool flag=false;
        for(auto f: target_floors_){
            if (current_floor_==f){
               flag=true; 
            }
        }
            if(flag==true){
                stop_timer_=4;
            }
        } else if (next_target < current_floor_) {
            current_floor_--;
            direction_ = Direction::DOWN;
        bool flag=false;
        for(auto f: target_floors_){
            if (current_floor_==f){
               flag=true; 
            }
        }
            if(flag==true){
                stop_timer_=4;
            }
        } else {
            // 到达目标楼层，开始停靠
            stop_timer_ = 4;  // 停靠4帧
        }
    }
    
    // 在停靠时接收乘客
    bool can_pickup() const {
        // if(stop_timer_ > 0 && static_cast<int>(passengers_.size()) < capacity_)
        DEBUG("stop_timer_: %d, passenger_.size: %d, capacity: %d \n",stop_timer_ ,static_cast<int>(passengers_.size()) , capacity_ );
        return stop_timer_ > 0 && static_cast<int>(passengers_.size()) < capacity_;
    }
    
    void pickup_passenger(const PassengerRequest& req) {
        if (static_cast<int>(passengers_.size()) < capacity_) {
            passengers_.push_back(req);
            DEBUG(
                "passergers_.size()== %d", passengers_.size()
            );
            add_target(req.to_floor);
        }
    }
    
    // 获取目标楼层列表（用于显示）
    const std::vector<int>& get_targets() const { return target_floors_; }
};

// 电梯系统类
class ElevatorSystem {
private:
    static const int NUM_FLOORS = 20;
    static const int NUM_ELEVATORS = 4;
    
    std::vector<Elevator> elevators_;
    std::vector<Floor> floors_;
    
    // 统计信息
    int total_wait_time_;
    int total_served_;
    
    // 随机数生成器（用于请求生成）
    std::mt19937 rng_;
    std::poisson_distribution<int> poisson_dist_;
    std::uniform_int_distribution<int> bool_dist_;
    std::uniform_int_distribution<int> floor_dist_;
    
    // 请求生成参数
    int total_people_;  // 总人数上限（200人）
    std::vector<int> floor_population_;  // 每层人数（每层10人）
    std::vector<std::vector<int>> floor_history_;  // 每层的行动历史
    int frame_counter_;  // 帧计数器，用于控制请求生成频率
    
public:
    ElevatorSystem()
        : total_wait_time_(0), total_served_(0),
          rng_(std::random_device{}()),
          poisson_dist_(2.0),  // 泊松分布参数
          bool_dist_(0, 1),
          floor_dist_(1, NUM_FLOORS),
          total_people_(200),
          frame_counter_(0) {
        
        // 初始化电梯
        for (int i = 0; i < NUM_ELEVATORS; ++i) {
            elevators_.emplace_back(i + 1, 1, 10);  // 从1楼开始
        }
        
        // 初始化楼层
        for (int i = 1; i <= NUM_FLOORS; ++i) {
            floors_.emplace_back(i);
        }
        
        // 初始化每层人数（每层10人）
        floor_population_.resize(NUM_FLOORS + 1, 10);
        
        // 初始化行动历史（每层记录向上/向下的概率）
        floor_history_.resize(NUM_FLOORS + 1, std::vector<int>(2, 0));
    }
    
    // 更新系统状态（每帧调用）
    void update() {
        // 更新所有楼层等待时间
        for (auto& floor : floors_) {
            floor.increment_wait_time();
        }
        
        // 更新所有电梯
        for (auto& elevator : elevators_) {
            elevator.update();
            // 检查电梯是否可以接收乘客
            if (elevator.can_pickup()) {
                int floor_num = elevator.current_floor();
                Floor& floor = floors_[floor_num - 1];
                // 根据电梯方向接收乘客
                if (elevator.direction() == Direction::UP ) {
                    while(elevator.can_pickup()&& floor.has_up_request()){
                    PassengerRequest req = floor.pop_up_request();
                    elevator.pickup_passenger(req);
                    total_wait_time_ += req.wait_time;
                    total_served_++;
                    }
                } else if (elevator.direction() == Direction::DOWN ) {
                    while(elevator.can_pickup()&& floor.has_down_request()){
                    PassengerRequest req = floor.pop_down_request();
                    elevator.pickup_passenger(req);
                    total_wait_time_ += req.wait_time;
                    total_served_++;
                    }
                } else if (elevator.direction() == Direction::IDLE) {
                    // 空闲时，可以接收任意方向的乘客
                    while(elevator.can_pickup()&& floor.has_up_request()){
                        PassengerRequest req = floor.pop_up_request();
                        elevator.pickup_passenger(req);
                        total_served_++;
                        total_wait_time_ += req.wait_time;
                        elevator.direction_ = Direction::UP;
                    }
                    while(elevator.direction()!=Direction::UP&&elevator.can_pickup()&& floor.has_down_request()){
                        PassengerRequest req = floor.pop_down_request();
                        elevator.pickup_passenger(req);
                        total_served_++;
                        total_wait_time_ += req.wait_time;
                        elevator.direction_ = Direction::DOWN;
                    }
                }
            }
        }
        
        // 生成新的请求（随机）- 每5帧生成一次，降低频率
        frame_counter_++;
        if (frame_counter_ >= 5) {
            frame_counter_ = 0;
            generate_requests();
        }
    }
    
    // 生成随机请求
    void generate_requests() {
        // 随机选择几层生成请求（而不是每层都生成）
        std::uniform_int_distribution<int> floor_count_dist(1, 3);  // 每次1-3层
        int floors_to_generate = floor_count_dist(rng_);
        
        for (int i = 0; i < floors_to_generate; ++i) {
            int floor = floor_dist_(rng_);
            
            // 每层最多生成1个请求
            int requests = 1;
            requests = std::min(requests, floor_population_[floor]);  // 不超过该层人数
            
            for (int i = 0; i < requests; ++i) {
                // 根据历史决定方向（考虑边界情况）
                Direction dir;
                if (floor == 1) {
                    // 1楼只能向上
                    dir = Direction::UP;
                } else if (floor == NUM_FLOORS) {
                    // 顶层只能向下
                    dir = Direction::DOWN;
                } else {
                    // 其他楼层随机选择方向
                    dir = (bool_dist_(rng_) == 0) ? Direction::UP : Direction::DOWN;
                }
                
                // 确定目标楼层
                int target_floor;
                if (dir == Direction::UP) {
                    // 向上：目标楼层在 floor+1 到 NUM_FLOORS 之间
                    // 由于前面已经检查了边界，这里 floor < NUM_FLOORS 一定成立
                    std::uniform_int_distribution<int> up_dist(floor + 1, NUM_FLOORS);
                    target_floor = up_dist(rng_);
                } else {
                    // 向下：目标楼层在 1 到 floor-1 之间
                    // 由于前面已经检查了边界，这里 floor > 1 一定成立
                    std::uniform_int_distribution<int> down_dist(1, floor - 1);
                    target_floor = down_dist(rng_);
                }
                
                PassengerRequest req(floor, target_floor);
                floors_[floor - 1].add_request(req);
                
                // 分配电梯
                assign_elevator(req);
            }
        }
    }
    
    // 分配电梯给请求（简单策略：选择最近且同方向的电梯）
    void assign_elevator(const PassengerRequest& req) {
        int best_elevator = -1;
        int min_distance = NUM_FLOORS + 1;
        
        for (size_t i = 0; i < elevators_.size(); ++i) {
            const Elevator& e = elevators_[i];
            int distance = std::abs(e.current_floor() - req.from_floor);
            
            // 优先选择同方向且路径上的电梯
            bool is_on_path = false;
            if (e.direction() == Direction::UP && req.direction == Direction::UP &&
                e.current_floor() <= req.from_floor) {
                is_on_path = true;
            } else if (e.direction() == Direction::DOWN && req.direction == Direction::DOWN &&
                       e.current_floor() >= req.from_floor) {
                is_on_path = true;
            } else if (e.direction() == Direction::IDLE) {
                is_on_path = true;
            }
            
            if (is_on_path && distance < min_distance) {
                min_distance = distance;
                best_elevator = i;
            }
        }
        
        // 如果没找到合适的，选择最近的
        if (best_elevator == -1) {
            for (size_t i = 0; i < elevators_.size(); ++i) {
                const Elevator& e = elevators_[i];
                int distance = std::abs(e.current_floor() - req.from_floor);
                if (distance < min_distance) {
                    min_distance = distance;
                    best_elevator = i;
                }
            }
        }
        
        if (best_elevator >= 0) {
            elevators_[best_elevator].add_target(req.from_floor);
        }
    }
    
    // 获取电梯（用于显示）
    const std::vector<Elevator>& get_elevators() const { return elevators_; }
    const std::vector<Floor>& get_floors() const { return floors_; }
    
    // 获取统计信息
    int total_wait_time() const { return total_wait_time_; }
    int total_served() const { return total_served_; }
};

} // namespace elevator_sim
