#include <stdio.h>
#include <cstdlib>

int inputInteger;
bool isOdd;
bool verbose = true;
int main(int a, char* b[]){
    if(b[1] != NULL) {
        inputInteger = atoi(b[1]);
        verbose = false;
    }
    if (verbose == true){
        printf("Input the number to check if Odd or Even: ");
        scanf("%d", &inputInteger);
    }
    if (inputInteger%2 == 0) {
        isOdd = false;
        printf("%d is Even.", inputInteger);
        return 0;
    } else {
        printf("%d is Odd.", inputInteger);
        isOdd = true;
        return 1;
    }
};
