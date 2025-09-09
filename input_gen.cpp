#include <iostream>
#include <fstream>
#include <vector>
#include <algorithm>
#include <random>
#include <ctime>
using namespace std;

int main() {
    // Open the input file
    std::ifstream infile("input.txt");
    if (!infile) {
        std::cerr << "Error: Unable to open input file!" << std::endl;
        return 1;
    }

    // Define the parameters
    int num_nodes = 0, max_weight = 0;
    double density = 0.0;

    // Read values from the input file
    infile >> num_nodes >> density >> max_weight;

    // Close the file after reading
    infile.close();

    // Calculate the number of edges based on density
    int num_edges = static_cast<int>(density * num_nodes * (num_nodes - 1));

    // Output the values to verify
    std::cout << "num_nodes = " << num_nodes << std::endl;
    std::cout << "density = " << density << std::endl;
    std::cout << "num_edges = " << num_edges << std::endl;
    std::cout << "max_weight = " << max_weight << std::endl;

    // File name for the edges with weights
    std::string weights_file = "edges.txt";

    // Seed for random number generation
    std::srand(std::time(0));
    std::random_device rd;
    std::mt19937 gen(rd());

    // Generate all possible edges
    std::vector<std::pair<int, int>> all_edges;
    for (int i = 0; i < num_nodes; ++i) {
        for (int j = 0; j < num_nodes; ++j) {
            if (i != j) {  // Avoid self-loops
                all_edges.emplace_back(i, j);
            }
        }
    }

    // Shuffle the edges
    std::shuffle(all_edges.begin(), all_edges.end(), gen);

    // Select the first num_edges edges and assign random weights
    std::ofstream wf(weights_file);
    if (wf.is_open()) {
        for (int i = 0; i < num_edges; ++i) {
            int source = all_edges[i].first;
            int target = all_edges[i].second;
            int weight = 1 + (std::rand() % max_weight);
            wf << source << " " << target << " " << weight << "\n";
        }
        wf.close();
    } else {
        std::cerr << "Error: Unable to open " << weights_file << "\n";
        return 1;
    }

    std::cout << "Generated '" << weights_file << "' with " << num_edges 
              << " edges." << std::endl;

    return 0;
}
