#include <iostream>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <fstream>
#include <chrono>
#include <pthread.h>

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
    pthread_mutex_t bucketMutex;

    struct ThreadData {
        DeltaStepping* instance;
        unsigned int threadId;
        bool isLight;
        const vector<nodeIdT>* currentBucket; // Pointer to avoid reference issues in threads
    };

    void relax(nodeIdT node, distT newDist);
    void relaxEdges(nodeIdT node, bool isLight);
    static void* threadWorker(void* arg);

public:
    DeltaStepping(const Graph& g, weightT d, unsigned int threads);
    ~DeltaStepping();
    void processBucketParallel(vector<nodeIdT>& currentBucket);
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
    pthread_mutex_init(&bucketMutex, nullptr);
}

// Destructor
DeltaStepping::~DeltaStepping() {
    pthread_mutex_destroy(&bucketMutex);
}

// Relax function
void DeltaStepping::relax(nodeIdT node, distT newDist) {
    if (newDist < distances[node]) {
        distances[node] = newDist;
        unsigned int bucketIndex = newDist / delta;
        pthread_mutex_lock(&bucketMutex);
        if (bucketIndex >= buckets.size()) buckets.resize(bucketIndex + 1);
        buckets[bucketIndex].push_back(node);
        pthread_mutex_unlock(&bucketMutex);
    }
}

// Relax edges (light and heavy)
void DeltaStepping::relaxEdges(nodeIdT node, bool isLight) {
    for (const auto& edge : graph[node]) {
        nodeIdT dest = edge.first;
        weightT weight = edge.second;
        if ((isLight && weight <= delta) || (!isLight && weight > delta)) {
            relax(dest, distances[node] + weight);
        }
    }
}

// Thread worker function
void* DeltaStepping::threadWorker(void* arg) {
    ThreadData* data = static_cast<ThreadData*>(arg);
    DeltaStepping* instance = data->instance;
    unsigned int threadId = data->threadId;
    const vector<nodeIdT>* currentBucket = data->currentBucket;
    bool isLight = data->isLight;

    for (size_t i = threadId; i < currentBucket->size(); i += instance->numThreads) {
        instance->relaxEdges((*currentBucket)[i], isLight);
    }

    return nullptr;
}

// Process a bucket in parallel using a moved bucket
void DeltaStepping::processBucketParallel(vector<nodeIdT>& currentBucket) {
    pthread_t threads[numThreads];
    ThreadData threadData[numThreads];

    // Process light edges
    for (unsigned int i = 0; i < numThreads; ++i) {
        threadData[i] = {this, i, true, &currentBucket};
        pthread_create(&threads[i], nullptr, threadWorker, &threadData[i]);
    }
    for (unsigned int i = 0; i < numThreads; ++i) {
        pthread_join(threads[i], nullptr);
    }

    // Process heavy edges
    for (unsigned int i = 0; i < numThreads; ++i) {
        threadData[i] = {this, i, false, &currentBucket};
        pthread_create(&threads[i], nullptr, threadWorker, &threadData[i]);
    }
    for (unsigned int i = 0; i < numThreads; ++i) {
        pthread_join(threads[i], nullptr);
    }
}

// Run the algorithm with updated handling of dynamic buckets
void DeltaStepping::run(nodeIdT source) {
    relax(source, 0); // Initialize source distance

    for (unsigned int bucketIndex = 0; bucketIndex < buckets.size(); ++bucketIndex) {
        while (!buckets[bucketIndex].empty()) {
            vector<nodeIdT> currentBucket = move(buckets[bucketIndex]);
            buckets[bucketIndex].clear();
            processBucketParallel(currentBucket);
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
    ds.run(1);
    auto end_time = chrono::high_resolution_clock::now();

    vector<distT> distances = ds.getDistances();

    // Open output file to write distances
    ofstream outFile("output_par_v1.txt");
    outFile << "Shortest distances from source node 0:\n";
    for (unsigned i = 0; i < distances.size(); ++i) {
        outFile << "Node " << i << ": " << (distances[i] == INF ? -1 : distances[i]) << "\n";
    }

    // Print time parameter and execution time both to terminal and file
    chrono::duration<double> duration = end_time - start_time;
    stringstream time_str;
    time_str << "Execution time: " << duration.count() << " seconds";
    
    cout << "Time parameter - " << time_str.str() << endl;
    outFile << "Time parameter - " << time_str.str() << endl;

    outFile.close(); // Close the output file

    return 0;
}
