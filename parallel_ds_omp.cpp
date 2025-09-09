#include <iostream>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <chrono>
#include <omp.h>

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
    unsigned int numThreads;

    void relax(nodeIdT node, distT newDist);
    void relaxEdges(const vector<nodeIdT>& currentBucket, bool isLight);

public:
    DeltaStepping(const Graph& g, weightT d, unsigned int threads);
    void run(nodeIdT source);
    vector<distT> getDistances() const;
};

// Constructor
DeltaStepping::DeltaStepping(const Graph& g, weightT d, unsigned int threads)
    : delta(d), numThreads(threads), graph(g.getAdjacencyList()) {
    numNodes = graph.size();
    if (delta <= 0) throw invalid_argument("Delta must be greater than 0");
    distances.assign(numNodes, INF);
    unsigned int numBuckets = ceil((float)INF / delta) + 1;
    buckets.resize(numBuckets);
    omp_set_num_threads(numThreads); // Set the number of OpenMP threads
}

// Relax function
void DeltaStepping::relax(nodeIdT node, distT newDist) {
    if (newDist < distances[node]) {
        unsigned int bucketIndex = newDist / delta;
        #pragma omp critical
        {
            if (bucketIndex >= buckets.size()) {
                buckets.resize(bucketIndex + 1); // Resize safely
            }
            if (newDist < distances[node]) {
                distances[node] = newDist;
                buckets[bucketIndex].push_back(node);
            }
        }
    }
}

// Relax edges (light and heavy)
void DeltaStepping::relaxEdges(const vector<nodeIdT>& currentBucket, bool isLight) {
    #pragma omp parallel for schedule(dynamic)
    for (size_t i = 0; i < currentBucket.size(); ++i) {
        nodeIdT node = currentBucket[i];
        for (const auto& edge : graph[node]) {
            nodeIdT dest = edge.first;
            weightT weight = edge.second;
            if ((isLight && weight <= delta) || (!isLight && weight > delta)) {
                relax(dest, distances[node] + weight);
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
            relaxEdges(currentBucket, true);  // Process light edges
            relaxEdges(currentBucket, false); // Process heavy edges
        }
    }
}

// Get distances
vector<distT> DeltaStepping::getDistances() const {
    return distances;
}

// Main function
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
    unsigned int numThreads = 8;
    DeltaStepping ds(graph, delta, numThreads);
    ds.run(1); // Run the algorithm starting from source node 1
    auto end_time = chrono::high_resolution_clock::now();

    vector<distT> distances = ds.getDistances();

    // Open the output file for writing
    ofstream outFile("output_omp.txt");

    // Print distances to the file
    outFile << "Shortest distances from source node 0:\n";
    for (unsigned i = 0; i < distances.size(); ++i) {
        outFile << "Node " << i << ": " << (distances[i] == INF ? -1 : distances[i]) << "\n";
    }

    // Calculate execution time
    chrono::duration<double> duration = end_time - start_time;
    
    // Format the execution time
    stringstream time_str;
    time_str << "Execution time: " << duration.count() << " seconds";

    // Print the time parameter to both the terminal and the output file
    cout << time_str.str() << endl;
    outFile << time_str.str() << endl;

    // Close the output file
    outFile.close();

    return 0;
}
