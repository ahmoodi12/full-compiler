int counter = 0;
while (counter < 10) {
    counter = counter + 1;
    if (counter == 3) {
        continue;
    }
    if (counter == 8) {
        break;
    }
}
