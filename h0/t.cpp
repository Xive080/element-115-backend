#include "universal/ptr32.h"
struct A{PTR32(int) p; int n;}; static_assert(sizeof(A)==8);
int main(){}
