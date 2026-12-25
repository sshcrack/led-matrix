#include <vector>

#include "piece.hpp"

using namespace std;

#ifndef GRID_H
#define GRID_H

class Grid {
    public:
        Piece piece;
        bool gameOver;
        float clearedLines;
        vector<vector<int>> matrix;
        int score;
        bool isAnimating;
        vector<int> animatingLines;
        float clear_time;

        Grid(); 
        void clearLine(); 
        void rotatePiece();
        void movePiece(int dir, int ind);
        void gravity(int val);
        void fixPiece();
        void update();
        /// Runs the line clear; `progress` tells the renderer how far it is.
        void updateAnimation(float dt);
        float clearProgress() const { return clear_time / clear_duration; }
        static constexpr float clear_duration = 0.45f;
};

#endif