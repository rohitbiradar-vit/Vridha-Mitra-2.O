#include "dsa/tree.hpp"

namespace vridhamitra {
namespace dsa {

HierarchyTree::HierarchyTree(const std::string& rootLabel, const std::string& rootType)
    : root_(new TreeNode(rootLabel, rootType, 0)) {}

HierarchyTree::~HierarchyTree() {
    delete root_;
}

TreeNode* HierarchyTree::findOrAddChild(TreeNode* parent,
                                        const std::string& label,
                                        const std::string& type) {
    for (size_t i = 0; i < parent->children.size(); ++i) {
        if (parent->children[i]->label == label) {
            return parent->children[i];
        }
    }
    TreeNode* child = new TreeNode(label, type, 0);
    parent->children.push_back(child);
    return child;
}

void HierarchyTree::insertPath(const std::vector<std::string>& labels,
                               const std::vector<std::string>& types,
                               int leafIncrement) {
    if (labels.empty()) return;
    TreeNode* curr = root_;
    curr->count += leafIncrement;
    for (size_t i = 0; i < labels.size(); ++i) {
        if (labels[i].empty()) continue;
        std::string t = (i < types.size()) ? types[i] : "node";
        curr = findOrAddChild(curr, labels[i], t);
        curr->count += leafIncrement;
    }
}

const TreeNode* HierarchyTree::findRecursive(const TreeNode* node, const std::string& label) {
    if (!node) return nullptr;
    if (node->label == label) return node;
    for (size_t i = 0; i < node->children.size(); ++i) {
        const TreeNode* found = findRecursive(node->children[i], label);
        if (found) return found;
    }
    return nullptr;
}

const TreeNode* HierarchyTree::findNode(const std::string& label) const {
    return findRecursive(root_, label);
}

void HierarchyTree::preorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out) {
    if (!node) return;
    out.push_back(TreeVisitItem{node->label, node->node_type, depth, node->count});
    for (size_t i = 0; i < node->children.size(); ++i) {
        preorderRec(node->children[i], depth + 1, out);
    }
}

void HierarchyTree::inorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out) {
    if (!node) return;
    if (!node->children.empty()) {
        inorderRec(node->children[0], depth + 1, out);
    }
    out.push_back(TreeVisitItem{node->label, node->node_type, depth, node->count});
    for (size_t i = 1; i < node->children.size(); ++i) {
        inorderRec(node->children[i], depth + 1, out);
    }
}

void HierarchyTree::postorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out) {
    if (!node) return;
    for (size_t i = 0; i < node->children.size(); ++i) {
        postorderRec(node->children[i], depth + 1, out);
    }
    out.push_back(TreeVisitItem{node->label, node->node_type, depth, node->count});
}

std::vector<TreeVisitItem> HierarchyTree::preorderTraversal() const {
    std::vector<TreeVisitItem> out;
    preorderRec(root_, 0, out);
    return out;
}

std::vector<TreeVisitItem> HierarchyTree::inorderTraversal() const {
    std::vector<TreeVisitItem> out;
    inorderRec(root_, 0, out);
    return out;
}

std::vector<TreeVisitItem> HierarchyTree::postorderTraversal() const {
    std::vector<TreeVisitItem> out;
    postorderRec(root_, 0, out);
    return out;
}

} // namespace dsa
} // namespace vridhamitra
