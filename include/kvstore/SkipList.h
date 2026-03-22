#pragma once

#include "Arena.h"
#include <atomic>
#include <random>
#include <string>
#include <cassert>

namespace kvstore {

class SkipList {
private:
    struct Node {
        std::string key;
        std::string value;
        
        // Array of atomic pointers. We allocate variable space for this.
        std::atomic<Node*> next[1];

        Node(const std::string& k, const std::string& v) : key(k), value(v) {}
        
        Node* Next(int n) {
            assert(n >= 0);
            return next[n].load(std::memory_order_acquire);
        }
        void SetNext(int n, Node* x) {
            assert(n >= 0);
            next[n].store(x, std::memory_order_release);
        }
    };

public:
    explicit SkipList(Arena* arena) 
        : arena_(arena), max_height_(1), rnd_(0xdeadbeef) {
        head_ = NewNode("", "", kMaxHeight);
        for (int i = 0; i < kMaxHeight; i++) {
            head_->SetNext(i, nullptr);
        }
    }
    
    SkipList(const SkipList&) = delete;
    SkipList& operator=(const SkipList&) = delete;

    void Insert(const std::string& key, const std::string& value) {
        Node* prev[kMaxHeight];
        Node* x = FindGreaterOrEqual(key, prev);

        if (x != nullptr && x->key == key) {
            x->value = value;
            return;
        }

        int height = RandomHeight();
        if (height > GetMaxHeight()) {
            for (int i = GetMaxHeight(); i < height; i++) {
                prev[i] = head_;
            }
            max_height_.store(height, std::memory_order_relaxed);
        }

        x = NewNode(key, value, height);
        for (int i = 0; i < height; i++) {
            x->SetNext(i, prev[i]->Next(i));
            prev[i]->SetNext(i, x);
        }
    }

    bool Contains(const std::string& key) const {
        Node* x = FindGreaterOrEqual(key, nullptr);
        return x != nullptr && x->key == key;
    }

    bool Get(const std::string& key, std::string& value) const {
        Node* x = FindGreaterOrEqual(key, nullptr);
        if (x != nullptr && x->key == key) {
            value = x->value;
            return true;
        }
        return false;
    }

    class Iterator {
    public:
        explicit Iterator(const SkipList* list) : list_(list), node_(nullptr) {}
        
        bool Valid() const { return node_ != nullptr; }
        const std::string& Key() const { assert(Valid()); return node_->key; }
        const std::string& Value() const { assert(Valid()); return node_->value; }
        
        void Next() {
            assert(Valid());
            node_ = node_->Next(0);
        }
        
        void SeekToFirst() {
            node_ = list_->head_->Next(0);
        }
        
    private:
        const SkipList* list_;
        Node* node_;
    };

private:
    enum { kMaxHeight = 12 };
    
    inline int GetMaxHeight() const {
        return max_height_.load(std::memory_order_relaxed);
    }
    
    Node* NewNode(const std::string& key, const std::string& value, int height) {
        char* mem = arena_->AllocateAligned(
            sizeof(Node) + sizeof(std::atomic<Node*>) * (height - 1));
        return new (mem) Node(key, value);
    }
    
    int RandomHeight() {
        static const unsigned int kBranching = 4;
        int height = 1;
        while (height < kMaxHeight && ((rnd_() % kBranching) == 0)) {
            height++;
        }
        return height;
    }
    
    Node* FindGreaterOrEqual(const std::string& key, Node** prev) const {
        Node* x = head_;
        int level = GetMaxHeight() - 1;
        while (true) {
            Node* next = x->Next(level);
            if (next != nullptr && next->key < key) {
                x = next;
            } else {
                if (prev != nullptr) prev[level] = x;
                if (level == 0) return next;
                level--;
            }
        }
    }
    
    Arena* const arena_;
    Node* head_;
    std::atomic<int> max_height_;
    std::mt19937 rnd_;
};

} // namespace kvstore
