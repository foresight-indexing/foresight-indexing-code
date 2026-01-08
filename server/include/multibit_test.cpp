#include "multibit_trie.h"
#include <iostream>
#include <set>
#include <vector>

int main() {
    // MultibitTrie mt({0, 10, 18, 24, 30, 32, 64});
    MultibitTrie mt;
    for (auto c : mt.cuts) {
        cout << c << " ";
    }
    cout << endl;
    mt.insertPrefix(0xffff'ffff'ffff'ffff, 30, 100);
    mt.insertPrefix(0xffff'ffff'ffff'ffff, 32, 200);
    mt.insertPrefix(0xffff'0000'ffff'ffff, 28, 300);
    mt.insertPrefix(0xffff'0000'ffff'ffff, 30, 400);
    cout << mt.queryKey(0xffff'fff0'ffff'ffff) << endl;
    cout << mt.queryKey(0xffff'fff8'ffff'ffff) << endl;
    cout << mt.queryKey(0xffff'fffc'ffff'ffff) << endl;
    cout << mt.queryKey(0xffff'fffe'ffff'ffff) << endl;
    cout << mt.queryKey(0xffff'ffff'ffff'ffff) << endl;
    mt.print(mt.root, 0, 0);
    cout << mt.existKey(0xffff'ffff'ffff'ffff, 30) << endl;
    cout << mt.existKey(0xffff'ffff'ffff'ffff, 31) << endl;
    cout << mt.existKey(0xffff'ffff'ffff'ffff, 32) << endl;
    return 0;
}