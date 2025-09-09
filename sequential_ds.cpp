#include <iostream>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <chrono>
using namespace std;

typedef unsigned int nodeIdT;
typedef float weightT;
typedef float distT;
typedef vector<pair<nodeIdT, weightT>> edgeListT;
typedef vector<edgeListT> graphT;
typedef vector<vector<nodeIdT>> bucketT;

const distT INF = numeric_limits<distT>::max();

// Graph class for managing graph representation
class Graph {
private:
    graphT adjacencyList;
    unsigned int numNodes;

public:
    Graph(unsigned int nodes) : numNodes(nodes), adjacencyList(nodes) {}

    void addEdge(nodeIdT source, nodeIdT target, weightT weight) {
        if (source >= numNodes || target >= numNodes) {
            throw out_of_range("Invalid node index.");
        }
        adjacencyList[source].emplace_back(target, weight);
    }

    const graphT& getAdjacencyList() const {
        return adjacencyList;
    }
};

// Delta Stepping Algorithm class
class DeltaStepping {
private:
    graphT graph;
    vector<distT> distances;
    bucketT buckets;
    weightT delta;
    unsigned int numNodes;

    void relax(nodeIdT node, distT newDist);
    void processLightEdges(vector<nodeIdT>& bucket);
    void processHeavyEdges(vector<nodeIdT>& bucket);

public:
    DeltaStepping(const Graph& g, weightT d);
    void run(nodeIdT source);
    vector<distT> getDistances() const;
};

// Constructor
DeltaStepping::DeltaStepping(const Graph& g, weightT d) : delta(d) {
    graph = g.getAdjacencyList();
    numNodes = graph.size();
    if (delta <= 0) throw invalid_argument("Delta must be greater than 0");
    distances.assign(numNodes, INF);
    unsigned int numBuckets = ceil(INF / delta) + 1; // Proper bucket resizing
    buckets.resize(numBuckets);
}

// Relax function
void DeltaStepping::relax(nodeIdT node, distT newDist) {
    if (newDist < distances[node]) {
        distances[node] = newDist;
        unsigned int bucketIndex = newDist / delta;
        if (bucketIndex >= buckets.size()) buckets.resize(bucketIndex + 1);
        buckets[bucketIndex].push_back(node);
    }
}

// Process light edges
void DeltaStepping::processLightEdges(vector<nodeIdT>& bucket) {
    for (nodeIdT node : bucket) {
        for (const auto& edge : graph[node]) {
            if (edge.second <= delta) {
                relax(edge.first, distances[node] + edge.second);
            }
        }
    }
}

// Process heavy edges
void DeltaStepping::processHeavyEdges(vector<nodeIdT>& bucket) {
    for (nodeIdT node : bucket) {
        for (const auto& edge : graph[node]) {
            if (edge.second > delta) {
                relax(edge.first, distances[node] + edge.second);
            }
        }
    }
}

// Run the algorithm
void DeltaStepping::run(nodeIdT source) {
    relax(source, 0); // Initialize source distance

    for (unsigned int bucketIndex = 0; bucketIndex < buckets.size(); ++bucketIndex) {
        while (!buckets[bucketIndex].empty()) {
            vector<nodeIdT> currentBucket = move(buckets[bucketIndex]);
            buckets[bucketIndex].clear();
            processLightEdges(currentBucket); // Process light edges first
            processHeavyEdges(currentBucket); // Process heavy edges
        }
    }
}

// Get distances
vector<distT> DeltaStepping::getDistances() const {
    return distances;
}

// Example usage
int main() {
    ifstream edgesFile("edges.txt");
    if (!edgesFile.is_open()) {
        cerr << "Error opening file." << endl;
        return -1;
    }

    ifstream infile("input.txt");
    unsigned int numNodes = 0;
    infile >> numNodes;
    infile.close();

    Graph graph(numNodes);
    string line;
    while (getline(edgesFile, line)) {
        stringstream ss(line);
        nodeIdT source, target;
        weightT weight;
        ss >> source >> target >> weight;
        graph.addEdge(source, target, weight);
    }

    edgesFile.close();

    auto start_time = chrono::high_resolution_clock::now();
    weightT delta = 2.0;
    DeltaStepping ds(graph, delta);
    ds.run(1);

    auto end_time = chrono::high_resolution_clock::now();

    vector<distT> distances = ds.getDistances();
    
    // Open output file for storing distances
    ofstream outputFile("output_seq.txt");
    if (!outputFile.is_open()) {
        cerr << "Error opening output file." << endl;
        return -1;
    }

    // Print distances to the output file
    outputFile << "Shortest distances from source node 0:\n";
    for (unsigned i = 0; i < distances.size(); ++i) {
        outputFile << "Node " << i << ": " << (distances[i] == INF ? -1 : distances[i]) << "\n";
    }

    // Print time in terminal
    chrono::duration<double> duration = end_time - start_time;
    cout << "Time parameter - Execution time: " << duration.count() << " seconds" << endl;

    // Print time in output file
    outputFile << "Time parameter - Execution time: " << duration.count() << " seconds" << endl;

    // Close output file
    outputFile.close();

    return 0;
}
