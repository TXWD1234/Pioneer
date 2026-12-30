#include "Application.hpp"
//#include "tx/graphics.h"
int main() {
	for (u32 i = 0; i < 100; i++) {
		pe::WorldGenerator::generate(pe::WorldGeneratorParameters{ 6, {} });
	}
	//return application();
}