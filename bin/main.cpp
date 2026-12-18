#include <interpreter.h>

#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char** argv) {
  if (argc == 2) {
    std::ifstream file(argv[1]);
    if (!file.is_open()) {
      std::cerr << "Error: Could not open file " << argv[1] << std::endl;
      return 1;
    }

    bool success = interpreter::interpret(file, std::cout);
    file.close();

    if (!success) {
      std::cerr << "Error: Failed to interpret file" << std::endl;
      return 1;
    }
  } else {
    std::cout << "ITMOScript Interpreter" << std::endl;
    std::cout << "Enter code to execute (Ctrl+D to finish):" << std::endl;

    bool success = interpreter::interpret(std::cin, std::cout);

    if (!success) {
      std::cerr << "Error: Failed to interpret input" << std::endl;
      return 1;
    }
  }

  return 0;
}
