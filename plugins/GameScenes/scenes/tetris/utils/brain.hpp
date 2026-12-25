#pragma once

#include <vector>
#include "grid.hpp"
#include "neuralNetwork.hpp"

using namespace std;

class Brain {
    public:
        NeuralNetwork params;
        int score;

        Brain();
        Brain(NeuralNetwork params);
        /// `look_ahead` also weighs the next piece: 30 times slower, plays much better.
        string getBestMove(Grid grid, bool look_ahead = true);
        Brain crossover(Brain partner);
        vector<int> getColumnHeights(vector<vector<int>> grid);
        int getCompletedLines(vector<vector<int>> grid);
        int getAggregateHeight(vector<vector<int>> grid);
        int getBumpiness(vector<vector<int>> grid);
        int getHoles(vector<vector<int>> grid);
};