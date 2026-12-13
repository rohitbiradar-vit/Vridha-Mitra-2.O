#ifndef VRIDHAMITRA_DSA_TREE_HPP
#define VRIDHAMITRA_DSA_TREE_HPP

#include <string>
#include <vector>

namespace vridhamitra {
namespace dsa {

struct TreeNode {
    std::string label;
    std::string node_type; // e.g., "root", "state", "district", "city", "area", "category", "subcategory"
    int count = 0;         // number of veterans or cases associated with this node
    std::vector<TreeNode*> children;

    TreeNode(const std::string& lbl, const std::string& type, int c = 0)
        : label(lbl), node_type(type), count(c) {}

    ~TreeNode() {
        for (size_t i = 0; i < children.size(); ++i) {
            delete children[i];
        }
    }

    TreeNode(const TreeNode&) = delete;
    TreeNode& operator=(const TreeNode&) = delete;
};

struct TreeVisitItem {
    std::string label;
    std::string node_type;
    int depth = 0;
    int count = 0;
};

// General Hierarchy Tree used for:
// 1. Geographic Location Hierarchy: Country -> State -> District -> City -> Area
// 2. Emergency Category Taxonomy: Emergency -> Category -> Subcategory
// Provides Preorder, Inorder (first-child, root, remaining-children), and Postorder traversals.
class HierarchyTree {
public:
    HierarchyTree(const std::string& rootLabel, const std::string& rootType);
    ~HierarchyTree();

    HierarchyTree(const HierarchyTree&) = delete;
    HierarchyTree& operator=(const HierarchyTree&) = delete;

    TreeNode* root() { return root_; }
    const TreeNode* root() const { return root_; }

    // Inserts a path like {"Maharashtra", "Pune", "Pune", "Camp"} and increments leaf count
    void insertPath(const std::vector<std::string>& labels,
                    const std::vector<std::string>& types,
                    int leafIncrement = 1);

    const TreeNode* findNode(const std::string& label) const;

    std::vector<TreeVisitItem> preorderTraversal() const;
    std::vector<TreeVisitItem> inorderTraversal() const;
    std::vector<TreeVisitItem> postorderTraversal() const;

private:
    TreeNode* root_;

    static TreeNode* findOrAddChild(TreeNode* parent, const std::string& label, const std::string& type);
    static const TreeNode* findRecursive(const TreeNode* node, const std::string& label);
    static void preorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out);
    static void inorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out);
    static void postorderRec(const TreeNode* node, int depth, std::vector<TreeVisitItem>& out);
};

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_TREE_HPP
