// The shell loop-we need to read what user types,ignores blanks and exits cleanly.

//We need our own header file for the function prototypes and constants
#include <windows.h> //Core Win32 API functions(CreateProcess, WaitForSingleObject)
#include <stdio.h> //We can get printf and fgets, fprintf
#include <stdlib.h>
#include <string.h> //we can get strlen, strcmp, strtok

//#define --> a preprocessor directive that defines a constant value or macro that can be used throughout the code.
//macros(MAX_LINE) --> are used to define functions or constants that can be reused throughout the code.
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

        // In the event that the user types a command, we will need to read the line and splits into a program name and arguments.
        //
        #define MAX_ARGS 64
        //setting up the argument array to hold program name and arguments
        //args-->is a variable that will hold the program name and arguments passed to the shell
        char *args[MAX_ARGS];
        int argc = 0;
        //argc-->is a variable that will hold the number of arguments passed to the shell.
        char *token = strtok(line," \t");
        //strtok(string tokenize)-->searches (line) for spaces and tabs and it overwrites that space character in memory with a null terminator('\0') and hands back a pointer to start of the word.
        while (token != NULL && argc < MAX_ARGS -1){
            args[argc++] = token; //store the token in the args array and increment argc
            token = strtok(NULL," \t"); //get the next token
        }
        args[argc] = NULL; //null terminates the args array indicating end of arguments

        // ignore white space
        if (argc == 0){
            continue; //skip all spaces and return null and jumps to the top of while (1)
        }

        //handling built in commands like "cd" and "exit"
        if (strcmp(args[0],"exit") == 0){
            break;
            //strcmp()-->compares the first argument(args[0]) with the string "exit" and if they are equal, it returns 0 and we break out of the loop to exit the shell.

        }
        if (strcmp(args[0],"cd") == 0){
            if (argc < 2 ){
                fprintf(stderr,"Usage: cd <directory>\n");
            } else if (!SetCurrentDirectoryA(args[1])) {
                fprintf(stderr, "cd failed (Error %lu)\n", GetLastError());

            }
            continue; //skip to the next iteration of the loop after changing directory
        }

        //Temp testing
        // printf("Parsed argc = %d:\n", argc);
        // for (int i = 0; i <argc; i++){
        //     printf(" args[%d] = \"%s\"\n", i, args[i]);
        // }
    }
    return 0; //return 0 to indicate successful execution of program
}