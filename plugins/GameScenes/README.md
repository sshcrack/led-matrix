# Game Scenes Plugin

This plugin adds a self-playing game to your LED Matrix: nothing needs input, the AI plays on its own.

## Included Scenes

### Tetris
An automated Tetris game with AI playing.

The plugin includes a neural network that makes decisions about piece placement, rotation, and movement. The AI tries to maximize score by completing lines while building efficiently. The scene shows the current score plus a high score that survives game resets and matrix-service restarts; the current high score is also carried into desktop-offloaded rendering sessions. The game starts in the middle of play and starts over by itself when the board is full.

## Installation
If this plugin is not deleted from the plugins directory, install is automatic!