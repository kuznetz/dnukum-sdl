#pragma once
// ============================================================================
// entities.hpp - the level entity tables (M5).
//
// In the original the object tables are flat arrays of fixed-size records
// (4/6/8/10/12/30 bytes, see data::kEntityTables) with a separate word
// counter in DGROUP. In the remake the table content is stored byte by byte
// in the same form (EntityTable), so that:
//   * spawn (sub_1cbf7) and the handlers work with the original field
//     offsets (like es:bx+0/2/4/6/...);
//   * a dump of the WorldState tables can be checked directly against a
//     DGROUP dump of the recompiled original.
//
// The count field is the same word counter as ds:COUNT in the original. For
// the level tables it is the number of spawned records (incremented in
// sub_1cbf7); for the auxiliary tables (effects/projectiles/multi-sprites)
// it is the array capacity (the original looks for a free slot with a loop
// i < ds[COUNT]).
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/tables.hpp"
#include "world/world.hpp"

namespace duke::world {

// Storage of one DGROUP table: base/stride/counter address + raw bytes.
class EntityTable {
public:
    EntityTable() = default;
    EntityTable(uint16_t base, uint8_t stride, uint16_t counter_addr,
                uint16_t initial_count = 0)
        : base_(base), stride_(stride), counter_addr_(counter_addr)
    {
        if (stride == 0)
            throw std::invalid_argument("EntityTable: zero stride");
        set_count(initial_count);
    }

    uint16_t base() const { return base_; }
    uint8_t stride() const { return stride_; }
    uint16_t counter_addr() const { return counter_addr_; }

    uint16_t count() const { return count_; }
    void set_count(uint16_t n)
    {
        count_ = n;
        ensure_bytes(size_t(n) * size_t(stride_));
    }
    void clear_count() { count_ = 0; }

    // Address of a word/byte inside the array (byte offset from the table base).
    uint16_t get16(size_t byte_off) const
    {
        if (byte_off + 2 > bytes_.size())
            return 0;
        return uint16_t(bytes_[byte_off] | (uint16_t(bytes_[byte_off + 1]) << 8));
    }
    void set16(size_t byte_off, uint16_t v)
    {
        ensure_bytes(byte_off + 2);
        bytes_[byte_off] = uint8_t(v & 0xFF);
        bytes_[byte_off + 1] = uint8_t((v >> 8) & 0xFF);
    }

    uint8_t get8(size_t byte_off) const
    {
        return byte_off < bytes_.size() ? bytes_[byte_off] : 0;
    }
    void set8(size_t byte_off, uint8_t v)
    {
        ensure_bytes(byte_off + 1);
        bytes_[byte_off] = v;
    }

    // Access by record number and field offset within the record.
    uint16_t rec16(size_t rec, size_t off) const
    {
        return get16(rec * size_t(stride_) + off);
    }
    void set_rec16(size_t rec, size_t off, uint16_t v)
    {
        set16(rec * size_t(stride_) + off, v);
    }
    uint8_t rec8(size_t rec, size_t off) const
    {
        return get8(rec * size_t(stride_) + off);
    }
    void set_rec8(size_t rec, size_t off, uint8_t v)
    {
        set8(rec * size_t(stride_) + off, v);
    }

    // Take the next slot (count++), zeroing its bytes.
    size_t spawn_record()
    {
        const size_t idx = count_;
        set_count(static_cast<uint16_t>(count_ + 1));
        zero_record(idx);
        return idx;
    }

    void zero_record(size_t rec)
    {
        const size_t off = rec * size_t(stride_);
        if (off + stride_ <= bytes_.size())
            for (size_t i = 0; i < stride_; ++i)
                bytes_[off + i] = 0;
    }

    void ensure_bytes(size_t n)
    {
        if (bytes_.size() < n)
            bytes_.resize(n, 0);
    }

    const std::vector<uint8_t>& raw() const { return bytes_; }
    std::vector<uint8_t>& raw() { return bytes_; }

private:
    uint16_t base_ = 0;
    uint8_t stride_ = 0;
    uint16_t counter_addr_ = 0;
    uint16_t count_ = 0;
    std::vector<uint8_t> bytes_;
};

// The set of all DGROUP tables. Lookup by the base address (ds:BASE).
class EntityTables {
public:
    EntityTables()
    {
        auto add = [this](uint16_t base, uint8_t stride, uint16_t counter,
                          uint16_t initial_count) {
            if (EntityTable* ex = find(base)) {
                ex->set_count(initial_count);
                return;
            }
            tables_.emplace_back(base, stride, counter, initial_count);
        };

        // Tables filled by spawn (sub_1cbf7): unique bases/strides from
        // data::kEntityTables.
        for (const duke::data::EntityTableDesc& d : duke::data::kEntityTables)
            add(d.base, d.stride, d.countAddr, 0);

        // Auxiliary tables of the subsystems (effects/projectiles/
        // multi-sprites) and the table of far handlers ds:0x514B.
        add(0xD4C3, 0x08, 0x0518, duke::data::kEffectATableCap);
        add(0x551E, 0x06, 0x051A, duke::data::kEffectBTableCap);
        add(0x52DD, 0x08, 0x051C, duke::data::kProjectileTableCap);
        add(0xC8EB, 0x06, 0x051E, duke::data::kPlayerEventTableCap);
        add(0xD1CF, 0x06, 0x0520, duke::data::kEffectCTableCap);
        add(0xB63C, 0x08, 0x0522, duke::data::kLooseTableCap);
        add(0xCB6D, 0x08, 0xC295, duke::data::kPlayerShotTableCap);
        add(0x5320, 0x1E, 0x043E, duke::data::kMultiSpriteTableCap);
        add(0x514B, 0x04, 0x554D, 0);
    }

    EntityTable* find(uint16_t base)
    {
        for (EntityTable& t : tables_)
            if (t.base() == base)
                return &t;
        return nullptr;
    }
    const EntityTable* find(uint16_t base) const
    {
        for (const EntityTable& t : tables_)
            if (t.base() == base)
                return &t;
        return nullptr;
    }
    EntityTable& by_base(uint16_t base)
    {
        EntityTable* t = find(base);
        if (!t)
            throw std::runtime_error("EntityTables: unknown table base 0x"
                                     + hex16(base));
        return *t;
    }
    const EntityTable& by_base(uint16_t base) const
    {
        const EntityTable* t = find(base);
        if (!t)
            throw std::runtime_error("EntityTables: unknown table base 0x"
                                     + hex16(base));
        return *t;
    }

    const std::vector<EntityTable>& all() const { return tables_; }
    std::vector<EntityTable>& all() { return tables_; }

private:
    static std::string hex16(uint16_t v)
    {
        static constexpr char kHex[] = "0123456789abcdef";
        std::string s = "0000";
        s[0] = kHex[(v >> 12) & 0xF];
        s[1] = kHex[(v >> 8) & 0xF];
        s[2] = kHex[(v >> 4) & 0xF];
        s[3] = kHex[v & 0xF];
        return s;
    }

    std::vector<EntityTable> tables_;
};

// A typed wrapper (kept for future modules): the fixed record size is
// checked by static_assert in world.hpp.
template <typename RecordT>
class EntityStore {
public:
    explicit EntityStore(size_t capacity = 0)
        : records_(capacity) {}

    void clear() { count_ = 0; }

    RecordT& spawn()
    {
        if (count_ >= records_.size())
            records_.resize(records_.empty() ? 16 : records_.size() * 2);
        return records_[count_++];
    }

    size_t count() const { return count_; }
    size_t capacity() const { return records_.size(); }
    bool empty() const { return count_ == 0; }

    RecordT& operator[](size_t i) { return records_.at(i); }
    const RecordT& operator[](size_t i) const { return records_.at(i); }

private:
    std::vector<RecordT> records_;
    size_t count_ = 0;
};

} // namespace duke::world
