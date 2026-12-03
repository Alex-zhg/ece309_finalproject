// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"

#include <algorithm>
#include <utility>

MemoryIndex::~MemoryIndex() { clear(); }

MemoryIndex::Node*& MemoryIndex::link_for(std::uint64_t id) {
    //follow the link that owns this position, including the root link.
    Node** link = &root_;
    while (*link && (*link)->rec.id != id) {
        Node* node = *link;
        link = id < node->rec.id ? &node->left : &node->right;
    }
    return *link;
}

bool MemoryIndex::insert(MemoryRecord rec) {
    Node*& link = link_for(rec.id);
    if (link) return false;
    link = new Node{std::move(rec)};
    ++count_;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    const Node* node = root_;
    while (node) {
        if (node->rec.id == id) return &node->rec;
        node = id < node->rec.id ? node->left : node->right;
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    Node*& link = link_for(id);
    Node* node = link;
    if (!node) return false;
    if (node->left && node->right) {
        //The successor may have a right child that needs to take its place.
        Node** successor = &node->right;
        while ((*successor)->left) successor = &(*successor)->left;
        node->rec = std::move((*successor)->rec);
        node = *successor;
        *successor = node->right;
    } else {
        link = node->left ? node->left : node->right;
    }
    delete node;
    --count_;
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height_of(const Node* node) {
    if (!node) return 0;
    return 1 + std::max(height_of(node->left), height_of(node->right));
}

std::size_t MemoryIndex::height() const { return height_of(root_); }

void MemoryIndex::visit(const Node* node, const std::function<void(const MemoryRecord&)>& fn) {
    if (!node) return;
    visit(node->left, fn);
    fn(node->rec);
    visit(node->right, fn);
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    visit(root_, fn);
}

void MemoryIndex::destroy(Node* node) {
    if (!node) return;
    destroy(node->left);
    destroy(node->right);
    delete node;
}

void MemoryIndex::clear() {
    destroy(root_);
    root_ = nullptr;
    count_ = 0;
}
