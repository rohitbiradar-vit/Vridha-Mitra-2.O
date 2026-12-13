#ifndef VRIDHAMITRA_DSA_GRAPH_HPP
#define VRIDHAMITRA_DSA_GRAPH_HPP

#include <string>
#include <unordered_map>
#include <vector>

namespace vridhamitra {
namespace dsa {

struct GraphEdge {
    std::string target;
    double weight;
    std::string relation; // e.g., "assigned_caretaker", "admin_escalation", "network_hop"
};

struct ShortestPathResult {
    bool reachable = false;
    double total_distance = 0.0;
    std::vector<std::string> path;
};

// Weighted Adjacency-List Graph representing:
// 1. Care Network: Veteran <-> Caretaker <-> Admin/Hospital relationships (BFS & DFS).
// 2. Location Proximity Network: Configured area/care-hub nodes with nominal hop weights (Dijkstra).
// Note: Location graph weights model configured network distances, not live GPS road routes.
class CareNetworkGraph {
public:
    void addNode(const std::string& nodeId, const std::string& nodeType = "node");
    void addUndirectedEdge(const std::string& a,
                           const std::string& b,
                           double weight = 1.0,
                           const std::string& relation = "connected");
    void addDirectedEdge(const std::string& from,
                         const std::string& to,
                         double weight = 1.0,
                         const std::string& relation = "connected");

    std::vector<std::string> bfs(const std::string& startNode) const;
    std::vector<std::string> dfs(const std::string& startNode) const;
    ShortestPathResult dijkstraShortestPath(const std::string& startNode,
                                            const std::string& targetNode) const;

    const std::unordered_map<std::string, std::vector<GraphEdge>>& adjacencyList() const { return adj_; }
    const std::unordered_map<std::string, std::string>& nodeTypes() const { return node_types_; }
    void clear();

private:
    std::unordered_map<std::string, std::vector<GraphEdge>> adj_;
    std::unordered_map<std::string, std::string> node_types_;

    void dfsHelper(const std::string& current,
                   std::unordered_map<std::string, bool>& visited,
                   std::vector<std::string>& order) const;
};

} // namespace dsa
} // namespace vridhamitra

#endif // VRIDHAMITRA_DSA_GRAPH_HPP
