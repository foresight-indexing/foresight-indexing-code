#define BTREE_DEBUG
// #define BTREE_SLOTS 3

#include "../server.h"
using namespace std;

int main(int argc, char *argv[]) {
    bmap bt;
    if (argc >= 2) {
        btree_init(argv[1], bt);
    } else {
        btree_init("", bt);
    };
    return 0;
}
