#ifndef _WIN32

#include "linux/LinuxStudioApp.h"

int main(int argc, char** argv) {
  LinuxStudioApp app;
  return app.Run(argc, argv);
}

#endif  // !_WIN32
