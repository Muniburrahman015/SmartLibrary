// AVLTree.h - self-balancing binary search tree keyed by Book ID.
// Rule: at every node, |height(left) - height(right)| <= 1.
#pragma once
#include <cstddef>
#include "Book.h"

class AVLTree {
    struct Node {
        Book book;
        Node* left = nullptr;
        Node* right = nullptr;
        int height = 1;
        explicit Node(const Book& b) : book(b) {}
    };

    Node* root = nullptr;
    int count = 0;

    static int height(Node* n) { return n ? n->height : 0; }
    static int balanceFactor(Node* n) { return n ? height(n->left) - height(n->right) : 0; }
    static void updateHeight(Node* n) {
        int l = height(n->left), r = height(n->right);
        n->height = 1 + (l > r ? l : r);
    }

    //       y                x
    //      / \              / \ .
    //     x   C    --->    A   y
    //    / \                  / \ .
    //   A   B                B   C
    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        y->left = x->right;
        x->right = y;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    static Node* rotateLeft(Node* x) {     // mirror image of rotateRight
        Node* y = x->right;
        x->right = y->left;
        y->left = x;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    // Restore the AVL rule at this node after an insert or delete below it.
    static Node* rebalance(Node* n) {
        updateHeight(n);
        int bf = balanceFactor(n);
        if (bf > 1) {                              // left side too tall
            if (balanceFactor(n->left) < 0)        // LR case
                n->left = rotateLeft(n->left);
            return rotateRight(n);                 // LL case
        }
        if (bf < -1) {                             // right side too tall
            if (balanceFactor(n->right) > 0)       // RL case
                n->right = rotateRight(n->right);
            return rotateLeft(n);                  // RR case
        }
        return n;
    }

    Node* insert(Node* n, const Book& book, bool& added) {
        if (!n) { added = true; return new Node(book); }
        if (book.id < n->book.id)      n->left = insert(n->left, book, added);
        else if (book.id > n->book.id) n->right = insert(n->right, book, added);
        else return n;                             // duplicate ID: ignore
        return rebalance(n);
    }

    // Unlink the smallest node of a subtree and hand it back through 'smallest'.
    static Node* detachMin(Node* n, Node*& smallest) {
        if (!n->left) { smallest = n; return n->right; }
        n->left = detachMin(n->left, smallest);
        return rebalance(n);
    }

    Node* remove(Node* n, int id, bool& removed) {
        if (!n) return nullptr;
        if (id < n->book.id)      n->left = remove(n->left, id, removed);
        else if (id > n->book.id) n->right = remove(n->right, id, removed);
        else {
            removed = true;
            Node* l = n->left;
            Node* r = n->right;
            delete n;
            if (!r) return l;
            Node* successor = nullptr;             // next larger ID takes its place
            r = detachMin(r, successor);
            successor->left = l;
            successor->right = r;
            return rebalance(successor);
        }
        return rebalance(n);
    }

    // Inorder traversal (left, node, right) visits IDs in ascending order.
    template <class Visit>
    static void inorder(Node* n, Visit& visit) {
        if (!n) return;
        inorder(n->left, visit);
        visit(n->book);
        inorder(n->right, visit);
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    // Returns the real height, or -1 if any AVL / BST rule is broken.
    static int check(Node* n, long long low, long long high) {
        if (!n) return 0;
        if (n->book.id <= low || n->book.id >= high) return -1;
        int l = check(n->left, low, n->book.id);
        int r = check(n->right, n->book.id, high);
        if (l < 0 || r < 0 || l - r > 1 || r - l > 1) return -1;
        int h = 1 + (l > r ? l : r);
        return h == n->height ? h : -1;
    }

public:
    AVLTree() = default;
    ~AVLTree() { destroy(root); }
    AVLTree(const AVLTree&) = delete;
    AVLTree& operator=(const AVLTree&) = delete;

    void insert(const Book& book) {
        bool added = false;
        root = insert(root, book, added);
        if (added) count++;
    }

    Book* search(int id) {                 // O(log n): halve the tree each step
        Node* n = root;
        while (n) {
            if (id == n->book.id) return &n->book;
            n = id < n->book.id ? n->left : n->right;
        }
        return nullptr;
    }

    bool remove(int id) {
        bool removed = false;
        root = remove(root, id, removed);
        if (removed) count--;
        return removed;
    }

    template <class Visit>
    void forEach(Visit visit) const { inorder(root, visit); }

    int size() const { return count; }
    int treeHeight() const { return height(root); }
    int rootBalance() const { return balanceFactor(root); }
    bool isValid() const { return check(root, -1, 1LL << 62) >= 0; }
    std::size_t memoryBytes() const { return sizeof(*this) + count * sizeof(Node); }
};
