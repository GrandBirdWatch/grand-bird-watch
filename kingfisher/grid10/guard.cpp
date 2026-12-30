// SEH isolates the title API call from the C++ code holding the session.
extern "C" int __attribute__((noinline)) guarded(int(*fn)(void*),void* p) {
    __try { return fn(p); }
    __except(1) { return -1; }
}
