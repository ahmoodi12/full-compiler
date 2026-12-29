int main() {
    int x = 0;
    int y;
    if (x < 10) {
        int y = 10;
        x = x + 1;
    } else {
        x = x - 1;
    }
    
    while (x < 20) {
        x++;
    }
    return x;
}
