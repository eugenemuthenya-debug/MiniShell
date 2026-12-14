// The shell loop-we need to read what user types,ignores blanks and exits cleanly.

//We need our own header file for the function prototypes and constants
#include <windows.h> //Core Win32 API functions(CreateProcess, WaitForSingleObject)
#include <stdio.h> //We can get printf and fgets, fprintf
#include <stdlib.h>
#include <string.h> //we can get strlen, strcmp, strtok

#define MAX_LINE 1024

int main(void){
    char line[MAX_LINE];

    while (1) {
        // Display the myshell prompt and flush stdout so it appears immediately
        printf("myshell> ");
        //this displays myshell on terminal
        fflush(stdout);
        //forces any buffered output waiting in the standard output stream to be written to the terminal immediately

        //Read user input fgets reads a line from stdin returns null on EOF or error
        if (fgets(line, sizeof(line),stdin)== NULL){
            printf("\n");
            break; //exit the loop cleanly if fgets returns NULL
        }

        //Remove the trailing newline character from the input line
        line[strcspn(line,"\r\n")] = '\0'; //replace the newline character with null terminator

        //Ignore empty lines if user pressed enter without typing anything
        if (line[0] == '\0'){
            continue; //skip to the next iteration of the loop
        }

        //Check if user typed "exit" to terminate the loop and exit the shell
        if (strcmp(line,"exit") == 0){
            break; //exit the loop if user typed "exit"
        }
        printf("You typed: %s\n",line);
    }
    return 0; //return 0 to indicate successful execution of program
}