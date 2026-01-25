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
public:
    int floor_num_;
    std::vector<PassengerRequest> up_queue_;    // 向上等待队列
    std::vector<PassengerRequest> down_queue_;  // 向下等待队列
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
    int target_floor;  // 目标楼层列表（按优先级排序）
    std::vector<PassengerRequest> passengers_;  // 内部乘客
    int capacity_;                // 容量
    int stop_timer_;              // 停靠计时器（剩余停靠帧数）
    
public:
    Direction direction_;         // 当前方向
    Elevator(int id, int initial_floor = 1, int capacity = 10)
        : id_(id), current_floor_(initial_floor), target_floor(initial_floor),
          capacity_(capacity), stop_timer_(4), direction_(Direction::IDLE) {}
    
    int id() const { return id_; }
    int current_floor() const { return current_floor_; }
    Direction direction() const { return direction_; }
    int passenger_count() const { return passengers_.size(); }
    int capacity() const { return capacity_; }
    bool is_stopped() const { return stop_timer_ > 0; }
    
    // 添加目标楼层
    void add_target(int floor) {
        if(direction_==Direction::DOWN && target_floor>floor){
            target_floor=floor;
        }
        else if(direction_==Direction::UP && target_floor<floor){
            target_floor=floor;
        }
        else{
            DEBUG("target floor is already set to %d \n",target_floor);
            target_floor=floor;
        }
    }
    
    
    // 更新电梯状态（每帧调用）
    void update() {
        // 移除到达目标楼层的乘客
        passengers_.erase(
            std::remove_if(passengers_.begin(), passengers_.end(),
                [this](const PassengerRequest& p) { return p.to_floor == current_floor_; }),
            passengers_.end()
        );
        
        if (passengers_.empty() &&target_floor==current_floor_) {
            DEBUG("passengers are empty, target floor is set to current floor \n");
            direction_ = Direction::IDLE;
            return;
        }
        if(target_floor>current_floor_){
            DEBUG("target floor is greater than current floor, direction is UP \n");
            direction_=Direction::UP;
            current_floor_++;
        }else if(target_floor<current_floor_){
            DEBUG("target floor is %d, current floor is %d \n",target_floor,current_floor_);
            DEBUG("target floor is less than current floor, direction is DOWN \n");
            direction_=Direction::DOWN;
            current_floor_--;
            DEBUG("current floor is %d \n",current_floor_);
        }else{
            DEBUG("target floor is equal to current floor, direction is IDLE \n");
            direction_=Direction::IDLE;
        }
    }
    
    // 在停靠时接收乘客
    bool can_pickup() const {
        // if(stop_timer_ > 0 && static_cast<int>(passengers_.size()) < capacity_)
        DEBUG("stop_timer_: %d, passenger_.size: %d, capacity: %d \n",stop_timer_ ,static_cast<int>(passengers_.size()) , capacity_ );
        return static_cast<int>(passengers_.size()) < capacity_;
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
        floor_history_.resize(NUM_FLOORS + 1, std::vector<int>(2, 0));//+1?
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
                    while(elevator.can_pickup() && floor.has_up_request()){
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
                    if(floor.has_up_request()){
                        while(elevator.can_pickup()&& floor.has_up_request()){
                            PassengerRequest req = floor.pop_up_request();
                            elevator.pickup_passenger(req);
                            DEBUG("pickup passenger from floor %d to floor %d \n",req.from_floor,req.to_floor);
                            total_served_++;
                            total_wait_time_ += req.wait_time;
                            elevator.direction_ = Direction::UP;
                        }
                    }else if(floor.has_down_request()){
                        while(elevator.can_pickup()&& floor.has_down_request()){
                            PassengerRequest req = floor.pop_down_request();
                            elevator.pickup_passenger(req);
                            DEBUG("pickup passenger from floor %d to floor %d \n",req.from_floor,req.to_floor);
                            total_served_++;
                            total_wait_time_ += req.wait_time;
                            elevator.direction_ = Direction::DOWN;
                        }
                 }
                }
            }
            if(floors_[elevator.current_floor()-1].has_up_request()){
                assign_elevator(floors_[elevator.current_floor()-1].up_queue_.front());
            }else if(floors_[elevator.current_floor()-1].has_down_request()){
                assign_elevator(floors_[elevator.current_floor()-1].down_queue_.front());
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
    
    // 分配电梯给请求（简单策略：选择按照最坏情况下最近的电梯）
    void assign_elevator(const PassengerRequest& req) {
        int best_elevator = 0;
        int best_distance=2*NUM_FLOORS; 
        for (size_t i = 0; i < elevators_.size(); ++i) {
            const Elevator& e = elevators_[i];
            int distance=0;
            if(e.direction()==Direction::IDLE){
                distance = std::abs(e.current_floor() - req.from_floor);
            }else if(e.direction()==req.direction){
                if(req.direction==Direction::UP ){
                    if(e.current_floor()<=req.from_floor){
                        distance = req.from_floor - e.current_floor();
                    }else{
                        distance = 2*NUM_FLOORS+ req.from_floor-e.current_floor();
                    }
                }else if(req.direction==Direction::DOWN ){
                    if(e.current_floor()>=req.from_floor){
                        distance = e.current_floor() - req.from_floor;
                    }else{
                        distance = 2*NUM_FLOORS+ e.current_floor()-req.from_floor;
                    }
                }
            }else if(req.direction!=e.direction()){
                if(req.direction==Direction::UP){
                    distance = req.from_floor + e.current_floor();
                }else if(req.direction==Direction::DOWN){
                    distance = 2 * NUM_FLOORS - e.current_floor() - req.from_floor;
                }
            }
            
            if(distance<best_distance){
                best_distance=distance;
                best_elevator=i;
            }
        }
        
        if (best_elevator >= 0) {
            DEBUG("assign elevator %d to request from floor %d to floor %d \n",best_elevator,req.from_floor,req.to_floor);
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
