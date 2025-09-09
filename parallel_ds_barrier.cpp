#include <iostream>
#include <fstream>
#include <unordered_map>
#include <sstream>
#include <vector>
#include <queue>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <condition_variable>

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
    unordered_map<nodeIdT, string> nodeNames;
    unsigned int numNodes;

public:
    Graph(unsigned int nodes) : numNodes(nodes), adjacencyList(nodes) {}

    void addEdge(nodeIdT source, nodeIdT target, weightT weight) {
        if (source >= numNodes || target >= numNodes) {
            throw out_of_range("Invalid node index.");
        }
        adjacencyList[source].emplace_back(target, weight);
    }

    void addNodeName(nodeIdT id, const string& name) {
        if (id >= numNodes) {
            throw out_of_range("Invalid node index.");
        }
        nodeNames[id] = name;
    }

    string getNodeName(nodeIdT id) const {
        auto it = nodeNames.find(id);
        if (it != nodeNames.end()) {
            return it->second;
        }
        return "Unknown";
    }

    const graphT& getAdjacencyList() const {
        return adjacencyList;
    }

    const unordered_map<nodeIdT, string>& getNodeNames() const {
        return nodeNames;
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

    mutex bucketMutex;
    condition_variable bucketCV;
    atomic<unsigned int> activeBuckets;

    mutex barrierMutex;
    condition_variable barrierCV;
    atomic<int> control;

    void relax(nodeIdT node, distT newDist);
    void relaxEdges(nodeIdT node, bool isLight);
    void processBucket(unsigned int bucketIndex, unsigned int threadCount);
    void printBuckets() const;

    void waitAtBarrier();

public:
    DeltaStepping(const Graph& g, weightT d);
    void run(nodeIdT source, unsigned int threadCount);
    vector<distT> getDistances() const;
};

// Constructor
DeltaStepping::DeltaStepping(const Graph& g, weightT d) : delta(d), control(1) {
    graph = g.getAdjacencyList();
    numNodes = graph.size();
    if (delta <= 0) throw invalid_argument("Delta must be greater than 0");
    distances.assign(numNodes, INF);
    unsigned int numBuckets = ceil((numNodes * d) / delta) + 1;
    buckets.resize(numBuckets);
}

// Relax function
void DeltaStepping::relax(nodeIdT node, distT newDist) {
    lock_guard<mutex> lock(bucketMutex);
    if (newDist < distances[node]) {
        distances[node] = newDist;
        unsigned int bucketIndex = newDist / delta;
        if (bucketIndex >= buckets.size()) buckets.resize(bucketIndex + 1);
        buckets[bucketIndex].push_back(node);
        bucketCV.notify_all();
    }
}

// Relax edges
void DeltaStepping::relaxEdges(nodeIdT node, bool isLight) {
    for (const auto& edge : graph[node]) {
        nodeIdT dest = edge.first;
        weightT weight = edge.second;
        if ((isLight && weight <= delta) || (!isLight && weight > delta)) {
            relax(dest, distances[node] + weight);
        }
    }
}

// Wait at the barrier
void DeltaStepping::waitAtBarrier() {
    unique_lock<mutex> lock(barrierMutex);
    barrierCV.wait(lock, [this]() { return control != 0; });
    if (control == -1) {
        throw runtime_error("Thread exiting due to control == -1");
    }
}

// Process a bucket
void DeltaStepping::processBucket(unsigned int bucketIndex, unsigned int threadCount) {
    while (true) {
        unique_lock<mutex> lock(bucketMutex);
        if (bucketIndex >= buckets.size() || buckets[bucketIndex].empty()) {
            return;
        }
        vector<nodeIdT> currentBucket = move(buckets[bucketIndex]);
        buckets[bucketIndex].clear();
        lock.unlock();

        // Parallel processing of light and heavy edges
        vector<thread> threads;
        size_t bucketSize = currentBucket.size();
        size_t chunkSize = (bucketSize + threadCount - 1) / threadCount;

        control = 1;  // Allow threads to run
        barrierCV.notify_all();

        for (unsigned int t = 0; t < threadCount; ++t) {
            threads.emplace_back([&, t]() {
                size_t start = t * chunkSize;
                size_t end = min(start + chunkSize, bucketSize);

                for (size_t i = start; i < end; ++i) {
                    nodeIdT node = currentBucket[i];
                    relaxEdges(node, true); // Process light edges
                }

                waitAtBarrier(); // Synchronize with the barrier
            });
        }
        for (auto& th : threads) th.join();
        threads.clear();

        for (unsigned int t = 0; t < threadCount; ++t) {
            threads.emplace_back([&, t]() {
                size_t start = t * chunkSize;
                size_t end = min(start + chunkSize, bucketSize);

                for (size_t i = start; i < end; ++i) {
                    nodeIdT node = currentBucket[i];
                    relaxEdges(node, false); // Process heavy edges
                }

                waitAtBarrier(); // Synchronize with the barrier
            });
        }
        for (auto& th : threads) th.join();
    }
}

// Run the algorithm
void DeltaStepping::run(nodeIdT source, unsigned int threadCount) {
    relax(source, 0); // Initialize source distance
    unsigned int currentBucketIndex = 0;

    while (currentBucketIndex < buckets.size()) {
        processBucket(currentBucketIndex, threadCount);
        ++currentBucketIndex;
    }

    // Set control to -1 to terminate threads
    control = -1;
    barrierCV.notify_all();
}

// Get distances
vector<distT> DeltaStepping::getDistances() const {
    return distances;
}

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

    // Initialize graph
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

    // Parameters for Delta Stepping
    weightT delta = 2;   // Adjust delta as required

    auto start_time = chrono::high_resolution_clock::now();
    unsigned int numThreads = 8; // Number of threads

    // Initialize and run Delta Stepping algorithm
    DeltaStepping ds(graph, delta);
    ds.run(1, numThreads); // Run from source node 0 with specified thread count

    auto end_time = chrono::high_resolution_clock::now();

    // Output shortest distances to file
    vector<distT> distances = ds.getDistances();
    ofstream output_file("output_barrier.txt");
    output_file << "Shortest distances from source node 0:\n";
    for (unsigned i = 0; i < distances.size(); ++i) {
        output_file << "Node " << i << ": " << (distances[i] == INF ? -1 : distances[i]) << "\n";
    }

    // Output execution time to file and terminal
    chrono::duration<double> duration = end_time - start_time;
    output_file << "Time parameter - Execution time: " << duration.count() << " seconds\n";
    cout << "Execution time: " << duration.count() << " seconds" << endl;

    output_file.close();
    return 0;
}
