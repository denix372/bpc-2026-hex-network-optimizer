#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include <queue>
#include <set>
#include <cmath>

std::map<std::string, int> converter_resource_to_type = {
    {"C0", 0}, {"C1", 1}, {"C2", 2}, {"C3", 3}, {"C4", 4}, {"C31", 5}
};

struct Hex {
    int component;
    int se;
    int nodes[6];
};

struct Resource {
    int r[5];
    
    int& energy() { return r[0]; }
    int& water()  { return r[1]; }
    int& data()   { return r[2]; }
    int& ram()    { return r[3]; }
    int& gpu()    { return r[4]; }
    
    int total() const { return r[0]+r[1]+r[2]+r[3]+r[4]; }
    int minVal() const { return *std::min_element(r, r+5); }
    int maxVal() const { return *std::max_element(r, r+5); }
    int minIdx() const { return std::min_element(r, r+5) - r; }
    int maxIdx() const { return std::max_element(r, r+5) - r; }
    
    int diversity() const {
        int d = 0;
        for(int i = 0; i < 5; i++) if(r[i] > 0) d++;
        return d;
    }
};

struct Node {
    int index;
    int converterMask;
    std::vector<int> adjacentHexIndices;
    int resCount[5];
};

struct Edge {
    int u, v;
    int priority;
    
    bool operator<(const Edge& other) const {
        return priority < other.priority;
    }
};

class Board {
    std::vector<Hex> hexes;
    std::vector<Node> nodes;
    std::vector<std::string> commands;
    
    std::vector<int> adj[54];
    bool cables[54][54];
    bool dataCenters[54];
    int dataCenterLevels[54];
    int conversionRates[5];
    bool connected[54];
    
    int Z;
    int totalDCs;
    
    double scoreNode(int node) const {
        if (dataCenters[node]) return -1e9;
        for (int nb : adj[node]) {
            if (dataCenters[nb]) return -1e9;
        }
        
        double score = 0;
        const Node& n = nodes[node];
        
        int types = 0;
        for(int i = 0; i < 5; i++) if(n.resCount[i] > 0) types++;
        score += types * 30;
        
        int total = 0;
        for(int i = 0; i < 5; i++) total += n.resCount[i];
        score += total * 7;
        
        for (int hi : n.adjacentHexIndices) {
            const Hex& h = hexes[hi];
            if (h.se != 0) {
                score += (12 - std::abs(7 - h.se)) * 5;
            }
        }
        
        if (n.converterMask & (1 << 5)) score += 40;
        for(int i = 0; i < 5; i++) {
            if(n.converterMask & (1 << i)) score += 20;
        }
        
        if (connected[node]) score += 50;
        
        return score;
    }
    
    double scoreNodeInitial(int node) const {
        double score = 0;
        const Node& n = nodes[node];
        
        int types = 0;
        for(int i = 0; i < 5; i++) if(n.resCount[i] > 0) types++;
        score += types * 40;
        
        int total = 0;
        for(int i = 0; i < 5; i++) total += n.resCount[i];
        score += total * 7;
        
        for (int hi : n.adjacentHexIndices) {
            const Hex& h = hexes[hi];
            if (h.se != 0) {
                score += (12 - std::abs(7 - h.se)) * 5;
            }
        }
        
        if (n.converterMask & (1 << 5)) score += 50;
        for(int i = 0; i < 5; i++) {
            if(n.converterMask & (1 << i)) score += 24;
        }
        
        score += adj[node].size() * 4;
        
        return score;
    }
    
    void applyConverterRates(int mask) {
        for(int i = 0; i < 5; i++) {
            if(mask & (1 << i)) {
                conversionRates[i] = std::min(conversionRates[i], 2);
            }
        }
        if(mask & (1 << 5)) {
            for(int i = 0; i < 5; i++) {
                conversionRates[i] = std::min(conversionRates[i], 3);
            }
        }
    }
    
    bool isSafeToBuild(int node) const {
        if (dataCenters[node]) return false;
        for (int nb : adj[node]) {
            if (dataCenters[nb]) return false;
        }
        return true;
    }
    
    void markConnected(int node) {
        if (connected[node]) return;
        connected[node] = true;
        for (int nb : adj[node]) {
            if (cables[node][nb] && !connected[nb]) {
                markConnected(nb);
            }
        }
    }
    
    void rebuildConnected() {
        std::fill(connected, connected + 54, false);
        for (int i = 0; i < 54; i++) {
            if (dataCenters[i]) {
                markConnected(i);
            }
        }
    }
    
    void doConvert(Resource& res) {
        for(int iter = 0; iter < 20 && commands.size() < 48; iter++) {
            int maxI = res.maxIdx(), minI = res.minIdx();
            if(maxI == minI) break;
            if(res.r[maxI] < conversionRates[maxI] + 1) break;
            if(res.r[maxI] - res.r[minI] < conversionRates[maxI]) break;
            
            res.r[maxI] -= conversionRates[maxI];
            res.r[minI] += 1;
            commands.push_back("CONVERT " + std::to_string(maxI) + " " + std::to_string(minI));
        }
    }
    
    void doBuildCable(int u, int v) {
        if(cables[u][v]) return;
        cables[u][v] = cables[v][u] = true;
        commands.push_back("BUILD_CABLE " + std::to_string(u) + " " + std::to_string(v));
        if(connected[u] || connected[v]) {
            connected[u] = connected[v] = true;
            rebuildConnected();
        }
    }
    
    void doBuildDC(int node) {
        if(dataCenters[node]) return;
        dataCenters[node] = true;
        dataCenterLevels[node] = 1;
        totalDCs++;
        commands.push_back("BUILD_DC " + std::to_string(node));
        applyConverterRates(nodes[node].converterMask);
        connected[node] = true;
        rebuildConnected();
    }
    
    void doUpgradeDC(int node) {
        dataCenterLevels[node]++;
        commands.push_back("UPGRADE_DC " + std::to_string(node));
    }
    
    std::vector<int> findPath(int target) {
        if(connected[target]) return {target};
        
        int parent[54];
        bool visited[54];
        std::fill(parent, parent+54, -1);
        std::fill(visited, visited+54, false);
        
        std::queue<int> q;
        q.push(target);
        visited[target] = true;
        
        int found = -1;
        while(!q.empty() && found == -1) {
            int cur = q.front(); q.pop();
            for(int nb : adj[cur]) {
                if(!visited[nb]) {
                    visited[nb] = true;
                    parent[nb] = cur;
                    if(connected[nb]) {
                        found = nb;
                        break;
                    }
                    q.push(nb);
                }
            }
        }
        
        if(found == -1) return {};
        
        std::vector<int> path;
        int cur = found;
        while(cur != -1) {
            path.push_back(cur);
            cur = parent[cur];
        }
        return path;
    }
    
    int pathCableCost(const std::vector<int>& path) {
        int cost = 0;
        for(int i = 0; i+1 < (int)path.size(); i++) {
            if(!cables[path[i]][path[i+1]]) cost++;
        }
        return cost;
    }

public:
    Board(int Z, std::vector<Hex> hexes, std::vector<int> *converters) : Z(Z), hexes(hexes) {
        std::fill(&cables[0][0], &cables[0][0] + 54*54, false);
        std::fill(dataCenters, dataCenters+54, false);
        std::fill(dataCenterLevels, dataCenterLevels+54, 0);
        std::fill(connected, connected+54, false);
        std::fill(conversionRates, conversionRates+5, 4);
        totalDCs = 0;
        
        nodes.resize(54);
        for(int i = 0; i < 54; i++) {
            nodes[i].index = i;
            nodes[i].converterMask = 0;
            std::fill(nodes[i].resCount, nodes[i].resCount+5, 0);
        }
        
        for (int hi = 0; hi < (int)hexes.size(); hi++) {
            const auto& hex = hexes[hi];
            for (int i = 0; i < 6; i++) {
                int u = hex.nodes[i];
                int v = hex.nodes[(i + 1) % 6];
                if(std::find(adj[u].begin(), adj[u].end(), v) == adj[u].end()) {
                    adj[u].push_back(v);
                    adj[v].push_back(u);
                }
            }
            for (int i = 0; i < 6; i++) {
                int ni = hex.nodes[i];
                if(ni >= 0 && ni < 54) {
                    nodes[ni].adjacentHexIndices.push_back(hi);
                    if(hex.component >= 0 && hex.component < 5) {
                        nodes[ni].resCount[hex.component]++;
                    }
                }
            }
        }
        
        for (int i = 0; i < 6; i++) {
            for (int pos : converters[i]) {
                if (pos >= 0 && pos < 54) {
                    nodes[pos].converterMask |= (1 << i);
                }
            }
        }
    }
    
    void play() {
        std::vector<std::pair<double, int>> ranked;
        for(int i = 0; i < 54; i++) {
            ranked.push_back({scoreNodeInitial(i), i});
        }
        std::sort(ranked.rbegin(), ranked.rend());
        
        int sel1 = ranked[0].second;
        
        int sel2 = -1;
        for(int k = 1; k < (int)ranked.size(); k++) {
            int cand = ranked[k].second;
            bool isAdj = std::find(adj[sel1].begin(), adj[sel1].end(), cand) != adj[sel1].end();
            if(!isAdj && cand != sel1) {
                sel2 = cand;
                break;
            }
        }
        if(sel2 == -1) sel2 = ranked[1].second;
        
        dataCenters[sel1] = true;
        dataCenters[sel2] = true;
        dataCenterLevels[sel1] = 1;
        dataCenterLevels[sel2] = 1;
        totalDCs = 2;
        connected[sel1] = connected[sel2] = true;
        applyConverterRates(nodes[sel1].converterMask);
        applyConverterRates(nodes[sel2].converterMask);
        
        std::cout << "BUILD_DC " << sel1 << std::endl;
        std::cout << "BUILD_DC " << sel2 << std::endl;
        
        struct CableOption {
            int from, to;
            double score;
        };
        std::vector<CableOption> cableOpts;
        
        for(int nb : adj[sel1]) {
            if(nb != sel2) {
                cableOpts.push_back({sel1, nb, scoreNodeInitial(nb)});
            }
        }
        for(int nb : adj[sel2]) {
            if(nb != sel1) {
                cableOpts.push_back({sel2, nb, scoreNodeInitial(nb)});
            }
        }
        std::sort(cableOpts.begin(), cableOpts.end(), [](const CableOption& a, const CableOption& b) {
            return a.score > b.score;
        });
        
        int cablesBuilt = 0;
        std::set<int> usedTargets;
        for(auto& opt : cableOpts) {
            if(cablesBuilt >= 2) break;
            if(usedTargets.count(opt.to)) continue;
            
            cables[opt.from][opt.to] = cables[opt.to][opt.from] = true;
            connected[opt.to] = true;
            std::cout << "BUILD_CABLE " << opt.from << " " << opt.to << std::endl;
            usedTargets.insert(opt.to);
            cablesBuilt++;
        }
        
        rebuildConnected();
        fflush(stdout);
        
        for (int turn = 0; turn < Z; turn++) {
            int se;
            Resource res;
            commands.clear();
            
            if(!(std::cin >> se >> res.r[0] >> res.r[1] >> res.r[2] >> res.r[3] >> res.r[4])) break;
            
            doConvert(res);
            
            bool builtDC = false;
            if(res.r[0] >= 1 && res.r[1] >= 1 && res.r[2] >= 1 && res.r[3] >= 1 && commands.size() < 45) {
              
                int bestNode = -1;
                double bestScore = -1e9;
                
                for(int i = 0; i < 54; i++) {
                    if(!isSafeToBuild(i)) continue;
                    double s = scoreNode(i);
                    
                    if(!connected[i]) {
                        auto path = findPath(i);
                        if(path.empty()) continue;
                        int cableCost = pathCableCost(path);
                        int totalEnergy = 1 + cableCost; 
                        int totalWater = 1 + cableCost;
                        if(res.r[0] < totalEnergy || res.r[1] < totalWater) continue;
                        s -= cableCost * 10; 
                    }
                    
                    if(s > bestScore) {
                        bestScore = s;
                        bestNode = i;
                    }
                }
                
                if(bestNode >= 0 && bestScore > 0) {
                    if(!connected[bestNode]) {
                        auto path = findPath(bestNode);
                        bool canAfford = true;
                        int cableCost = pathCableCost(path);
                        if(res.r[0] < 1 + cableCost || res.r[1] < 1 + cableCost) {
                            canAfford = false;
                        }
                        if(canAfford) {
                            for(int j = 0; j+1 < (int)path.size(); j++) {
                                if(!cables[path[j]][path[j+1]]) {
                                    doBuildCable(path[j], path[j+1]);
                                    res.r[0]--;
                                    res.r[1]--;
                                }
                            }
                        } else {
                            bestNode = -1;
                        }
                    }
                    
                    if(bestNode >= 0 && connected[bestNode] && res.r[0] >= 1 && res.r[1] >= 1 && res.r[2] >= 1 && res.r[3] >= 1) {
                        doBuildDC(bestNode);
                        res.r[0]--;
                        res.r[1]--;
                        res.r[2]--;
                        res.r[3]--;
                        builtDC = true;
                    }
                }
            }
            
            while(res.r[0] >= 1 && res.r[1] >= 1 && commands.size() < 45) {
                int bestTarget = -1;
                double bestScore = -1e9;
                int bestFrom = -1;
                
                for(int i = 0; i < 54; i++) {
                    if(connected[i] || dataCenters[i]) continue;
                    for(int nb : adj[i]) {
                        if(connected[nb] && !cables[nb][i]) {
                            double s = scoreNode(i);
                            if(s > bestScore) {
                                bestScore = s;
                                bestTarget = i;
                                bestFrom = nb;
                            }
                        }
                    }
                }
                
                if(bestTarget < 0 || bestScore < 10) break;
                
                doBuildCable(bestFrom, bestTarget);
                res.r[0]--;
                res.r[1]--;
            }
            
            std::vector<std::pair<double, int>> upgradeCandidates;
            for(int i = 0; i < 54; i++) {
                if(!dataCenters[i]) continue;
                int level = dataCenterLevels[i];
                int costRam = level + 1;
                int costGpu = level + 2;
                if(res.r[3] >= costRam && res.r[4] >= costGpu) {
                    double s = 200.0 / (costRam + costGpu);
                    for(int j = 0; j < 5; j++) s += nodes[i].resCount[j] * 4;
                    upgradeCandidates.push_back({s, i});
                }
            }
            std::sort(upgradeCandidates.rbegin(), upgradeCandidates.rend());
            
            for(auto& [s, node] : upgradeCandidates) {
                int level = dataCenterLevels[node];
                int costRam = level + 1;
                int costGpu = level + 2;
                if(res.r[3] >= costRam && res.r[4] >= costGpu && commands.size() < 48) {
                    doUpgradeDC(node);
                    res.r[3] -= costRam;
                    res.r[4] -= costGpu;
                }
            }
            doConvert(res);
            
            std::cout << commands.size() << std::endl;
            for(const auto& cmd : commands) {
                std::cout << cmd << std::endl;
            }
            fflush(stdout);
        }
    }
};

int main() {
    int B;
    std::cin >> B;
    
    for (int blueprint = 0; blueprint < B; blueprint++) {
        int Z;
        std::cin >> Z;
        
        std::vector<Hex> hexes(19);
        for (int i = 0; i < 19; i++) {
            int component, se, v0, v1, v2, v3, v4, v5;
            std::cin >> component >> se >> v0 >> v1 >> v2 >> v3 >> v4 >> v5;
            hexes[i] = {component, se, {v0, v1, v2, v3, v4, v5}};
        }
        
        std::vector<int> converters[6];
        for (int i = 0; i < 6; i++) {
            std::string resource;
            int count;
            std::cin >> resource >> count;
            for (int j = 0; j < count; j++) {
                int pos;
                std::cin >> pos;
                converters[converter_resource_to_type[resource]].push_back(pos);
            }
        }
        
        Board board(Z, hexes, converters);
        board.play();
    }
    return 0;
}