#include <cstdlib>
#include <strings.h>
#include <stdio.h>
#include <charconv>

int inputBased;
int indexToGet;
char intToString[16];
int indexOfLastDigit;
unsigned long long start0 = 0;
unsigned long long start1 = 1;
unsigned long long tmpCtr1;
unsigned long long tmpCtr2;
unsigned long long nextNum;
unsigned long long returnVal;
bool inputValidation = false;
bool repeatEntireProc = true;
bool verbose = false;
char repYN = 'n';
bool zeroBased = true;

int main(int e, char* f[]) {
	//thinking whether the looping is resetting every value
	//because there are times where
	//when yuo start doing looping some of those variables
	//you might have forgotten to reset..
	//in this case everything if I remember correctly that
	//goes in the loop is reset either explicitly
	//or via reassignment. The difference of '=' and '=='
	//is '=' is assignment, '==' is comparing
	if (f[1] != NULL){
		indexToGet = atoi(f[1]); //typecasting error here wrong variable too LOL
		if (f[2] != NULL) {
			if (*f[2] == '0' || *f[2] == '1'){
				inputBased = atoi(f[2]);
			}
		} else {
			inputBased = 0;
		}
	} else {
		verbose = true;
	}

	while (repeatEntireProc == true) {
		while(inputValidation == false){
			if (verbose == true) {
				printf("Do you want your Fibonacci Sequence to start with 0 or 1?(0/1): ");
				scanf("%d", &inputBased);
			}
			if (inputBased == 0 || inputBased == 1) {
				inputValidation = true;
			} else {
				printf("Try again and input either 0 or 1 as selection.\n");
				continue;
			}
		}
		if (verbose == true) {
			printf("You have selected a %d based(starting digit) Fibonacci Sequence Value Getter\n", inputBased);
			printf("Input the cardinal order of the Fibonacci Number you want to get: ");
			scanf("%d", &indexToGet);
		}

		if (inputBased == 0){
			tmpCtr1 = start0;
			tmpCtr2 = start1;
		} else{
			tmpCtr1 = start1;
			tmpCtr2 = start1;
		}

		for(int x = 1; x < indexToGet; x++){
			if (indexToGet == 1){
				returnVal = tmpCtr1;
			} else if (x == 2) {
				nextNum = tmpCtr2;
			} else {
				nextNum = tmpCtr2 + tmpCtr1;
				tmpCtr1 = tmpCtr2;
				tmpCtr2 = nextNum;
			}
		}

		returnVal = nextNum;
		//resets the values inside by making the first elements
		//equate to the end of line character '\0'
		//'terminator characters' this is one of them
		//like EOF for end of file..
		//that series of continuous 0s and 1s?
		//how do you think the computer knows when to end the
		//line or make a 'Enter' or Carriage Return?
		intToString[0] = '\0';

		//converts the integer value into a series of characters
		//elements in an character variable data type array.
		//so that we can get the last character to improve the code below pertaining to -st, -nd, -rd, and -th.
		auto [ptr, ec] = std::to_chars(intToString, intToString + sizeof(intToString), indexToGet);
		*ptr = '\0';

		//this time without using a external library to do something like .find, I'll show what the code is underneath that function... Essentially just loop
		//through every element in that array to find what you are looking for..
		//yeah pause there a bit thinking about what sizeof returns, the whole 0-based indexed versus actual object count, 5 elements means the index goes form 0-4
		//hence the condition is x < y, to not include 5 in
		//that sample. or it will throw an out of bounds error..

		for (int y = sizeof(intToString), x = 0; x < y; x++){
			if (intToString[x] == '\0' ) {
				// x - 1 because x is where the \0
				// we want the one before that.
				indexOfLastDigit = x - 1;
				break;
			}
		}

		//notice how comapring numbers you do not enclose
		//it quotes or '' or ""..
		//by enclosing it with 'c' in this language; a single ASCII character
		// "sdfjnskdjf" is for strings a collection of characters as a String
		//in this case we are using a character array so ''
		if (verbose == true) {
			if (intToString[indexOfLastDigit] == '1'){
				printf("The %dst fibonacci number in a %d based sequence is: %llu", indexToGet, inputBased, returnVal);
			} else if (intToString[indexOfLastDigit] == '2'){
				printf("The %dnd fibonacci number in a %d based sequence is: %llu", indexToGet, inputBased, returnVal);
			} else if (intToString[indexOfLastDigit] == '3'){
				printf("The %drd fibonacci number in a %d based sequence is: %llu", indexToGet, inputBased, returnVal);
			} else {
				printf("The %dth fibonacci number in a %d based sequence is: %llu", indexToGet, inputBased, returnVal);
			}
			printf("\nWant to query another number from the Fibonacci Sequence? (Y/N): ");
			scanf(" %c", &repYN);
			if (repYN == 'y' || repYN == 'Y') {
				//this modification below just now
				//allows the program to now ask again
				//whether to use 0 or 1 based sequence.
				inputValidation = false;
				continue;
			} else {
				repeatEntireProc = false;
			}
		} else {
			//not exactly what i want...
			//this will print the answer
			//but not exactly 'return' the answer in
			//the data typing we want
			//mainly because main is in 'int'
			//and this data is unsigned long long
			//we can 'print it out'
			//as a response
			//but it wouldn't count as a 'returned' value
			//from calling the program.. afaik..
			printf("%llu", returnVal);
			repeatEntireProc = false;
		}
	}

	return 0;
};
