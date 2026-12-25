// The camera of the picture that is being drawn: where something of the level is on the screen.
#pragma once

namespace scene {

struct Place { double x, y, z; };                 // in the level; y grows downward

void take();                                      // the game's thread, in every picture (bars::init)
// Any thread. Where it is in a window of this size, also outside of it; false: behind the camera.
bool project(const Place& p, int w, int h, double& x, double& y);

}  // namespace scene
