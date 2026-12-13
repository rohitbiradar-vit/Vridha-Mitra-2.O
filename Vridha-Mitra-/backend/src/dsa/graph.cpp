#include "dsa/graph.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace vridhamitra {
namespace dsa {

void CareNetworkGraph::addNode(const std::string& nodeId, const std::string& nodeType) {
    if (adj_.find(nodeId) == adj_.end()) {
        adj_[nodeId] = std::vector<GraphEdge>();
    }
    node_types_[nodeId] = nodeType;
}

void CareNetworkGraph::addDirectedEdge(const std::string& from,
                                       const std::string& to,
                                       double weight,
                                       const std::string& relation) {
    if (adj_.find(from) == adj_.end()) addNode(from);
    if (adj_.find(to) == adj_.end()) addNode(to);
    adj_[from].push_back(GraphEdge{to, weight, relation});
}

void CareNetworkGraph::addUndirectedEdge(const std::string& a,
                                         const std::string& b,
                                         double weight,
                                         const std::string& relation) {
    addDirectedEdge(a, b, weight, relation);
    addDirectedEdge(b, a, weight, relation);
}

std::vector<std::string> CareNetworkGraph::bfs(const std::string& startNode) const {
    std::vector<std::string> order;
    if (adj_.find(startNode) == adj_.end()) return order;

    std::unordered_map<std::string, bool> visited;
    std::queue<std::string> q;
    visited[startNode] = true;
    q.push(startNode);

    while (!q.empty()) {
        std::string curr = q.front();
        q.pop();
        order.push_back(curr);

        auto it = adj_.find(curr);
        if (it == adj_.end()) continue;
        for (size_t i = 0; i < it->second.size(); ++i) {
            const std::string& next = it->second[i].target;
            if (!visited[next]) {
                visited[next] = true;
                q.push(next);
            }
        }
    }
    return order;
}

void CareNetworkGraph::dfsHelper(const std::string& current,
                                 std::unordered_map<std::string, bool>& visited,
                                 std::vector<std::string>& order) const {
    visited[current] = true;
    order.push_back(current);

    auto it = adj_.find(current);
    if (it == adj_.end()) return;
    for (size_t i = 0; i < it->second.size(); ++i) {
        const std::string& next = it->second[i].target;
        if (!visited[next]) {
            dfsHelper(next, visited, order);
        }
    }
}

std::vector<std::string> CareNetworkGraph::dfs(const std::string& startNode) const {
    std::vector<std::string> order;
    if (adj_.find(startNode) == adj_.end()) return order;
    std::unordered_map<std::string, bool> visited;
    dfsHelper(startNode, visited, order);
    return order;
}

ShortestPathResult CareNetworkGraph::dijkstraShortestPath(const std::string& startNode,
                                                          const std::string& targetNode) const {
    ShortestPathResult res;
    if (adj_.find(startNode) == adj_.end() || adj_.find(targetNode) == adj_.end()) {
        return res;
    }

    const double kInf = std::numeric_limits<double>::infinity();
    std::unordered_map<std::string, double> dist;
    std::unordered_map<std::string, std::string> parent;

    for (auto it = adj_.begin(); it != adj_.end(); ++it) {
        dist[it->first] = kInf;
    }
    dist[startNode] = 0.0;

    typedef std::pair<double, std::string> DistPair;
    std::priority_queue<DistPair, std::vector<DistPair>, std::greater<DistPair>> pq;
    pq.push(std::make_pair(0.0, startNode));

    while (!pq.empty()) {
        DistPair top = pq.top();
        pq.pop();
        double d = top.first;
        const std::string u = top.second;

        if (d > dist[u]) continue;
        if (u == targetNode) break;

        auto it = adj_.find(u);
        if (it == adj_.end()) continue;
        for (size_t i = 0; i < it->second.size(); ++i) {
            const GraphEdge& e = it->second[i];
            if (e.weight < 0.0) continue; // Dijkstra requires non-negative weights
            double nd = d + e.weight;
            if (nd < dist[e.target]) {
                dist[e.target] = nd;
                parent[e.target] = u;
                pq.push(std::make_pair(nd, e.target));
            }
        }
    }

    if (dist[targetNode] == kInf) {
        return res;
    }

    res.reachable = true;
    res.total_distance = dist[targetNode];
    std::string curr = targetNode;
    while (true) {
        res.path.push_back(curr);
        if (curr == startNode) break;
        auto pit = parent.find(curr);
        if (pit == parent.end()) {
            res.reachable = false;
            res.path.clear();
            return res;
        }
        curr = pit->second;
    }
    std::reverse(res.path.begin(), res.path.end());
    return res;
}

void CareNetworkGraph::clear() {
    adj_.clear();
    node_types_.clear();
}

} // namespace dsa
} // namespace vridhamitra
