
extern "C" void KLE_Print(const char*);

extern "C" bool KLE_Entry() {
    KLE_Print("Hello from my first KLE process!\n");

    return true;
}

extern "C" void KLE_Shutdown() {
    KLE_Print("Goodbye from my KLE module.\n");
}
