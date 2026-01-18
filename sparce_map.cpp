#include <iostream>
#include <cmath>

struct MapConfig {
    static constexpr float RES = 0.25f;
    static constexpr int X_BUCKETS = 1600;    // 400m / 0.25m = 1600 列
    static constexpr int MAX_CELLS = 20000;   // 总共允许存储的有效单元格数量
    static constexpr float DECAY_RATE = 0.95f;
};

struct Cell {
    int32_t iy;           // 只存 iy，因为 ix 由列索引决定
    float value;
    int32_t next_in_col;  // 指向同列的下一个单元格索引
    bool active;
};

class ColumnSparseMap {
private:
    // 1. 列头数组：每个元素存储该列链表的“头指针”
    int32_t column_heads[MapConfig::X_BUCKETS];
    // 2. 静态单元池
    Cell cell_pool[MapConfig::MAX_CELLS];
    int32_t free_head;
    int32_t active_count;

public:
    ColumnSparseMap() {
        for (int i = 0; i < MapConfig::X_BUCKETS; ++i) column_heads[i] = -1;
        for (int i = 0; i < MapConfig::MAX_CELLS - 1; ++i) {
            cell_pool[i].active = false;
            cell_pool[i].next_in_col = i + 1;
        }
        cell_pool[MapConfig::MAX_CELLS - 1].next_in_col = -1;
        free_head = 0;
        active_count = 0;
    }

    // 辅助函数：世界 X 坐标映射到列索引 (带 Rolling Buffer 逻辑)
    int getWorldIx(float xw) const {
        int ix = static_cast<int>(std::floor(xw / MapConfig::RES));
        return (ix % MapConfig::X_BUCKETS + MapConfig::X_BUCKETS) % MapConfig::X_BUCKETS;
    }

    // 更新单元格
    void update(float xw, float yw, float delta) {
        int ix = getWorldIx(xw);
        int32_t iy = static_cast<int32_t>(std::floor(yw / MapConfig::RES));

        // 1. 在对应的 X 列中查找是否存在该 iy
        int32_t curr = column_heads[ix];
        while (curr != -1) {
            if (cell_pool[curr].iy == iy) {
                cell_pool[curr].value += delta;
                return;
            }
            curr = cell_pool[curr].next_in_col;
        }

        // 2. 插入新单元
        if (delta > 0 && free_head != -1) {
            int32_t new_idx = free_head;
            free_head = cell_pool[new_idx].next_in_col;

            cell_pool[new_idx].iy = iy;
            cell_pool[new_idx].value = delta;
            cell_pool[new_idx].active = true;
            
            // 插入列链表头部
            cell_pool[new_idx].next_in_col = column_heads[ix];
            column_heads[ix] = new_idx;
            active_count++;
        }
    }

    // X 方向范围搜索示例：获取 [x_min, x_max] 区间内的所有点
    void searchXRange(float x_min, float x_max) {
        int ix_start = getWorldIx(x_min);
        int ix_end = getWorldIx(x_max);

        // 注意：由于是 Rolling Buffer，ix_start 可能大于 ix_end，此处简化演示
        for (int i = ix_start; i != (ix_end + 1) % MapConfig::X_BUCKETS; i = (i + 1) % MapConfig::X_BUCKETS) {
            int32_t curr = column_heads[i];
            while (curr != -1) {
                // 处理该列中的点...
                // std::cout << "Found cell at ix=" << i << " iy=" << cell_pool[curr].iy << std::endl;
                curr = cell_pool[curr].next_in_col;
            }
        }
    }

    // 衰减
    void decay() {
        for (int i = 0; i < MapConfig::X_BUCKETS; ++i) {
            int32_t* prev_ptr = &column_heads[i];
            int32_t curr = column_heads[i];
            while (curr != -1) {
                cell_pool[curr].value *= MapConfig::DECAY_RATE;
                if (cell_pool[curr].value < 0.1f) {
                    // 回收逻辑
                    int32_t next_node = cell_pool[curr].next_in_col;
                    *prev_ptr = next_node;
                    cell_pool[curr].active = false;
                    cell_pool[curr].next_in_col = free_head;
                    free_head = curr;
                    curr = next_node;
                    active_count--;
                } else {
                    prev_ptr = &cell_pool[curr].next_in_col;
                    curr = cell_pool[curr].next_in_col;
                }
            }
        }
    }
};