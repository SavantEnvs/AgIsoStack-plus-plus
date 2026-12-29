// Leak detection is off for every fuzz binary: leaks are not the bug class this project fuzzes for.
extern "C" int __lsan_is_turned_off() { return 1; }
