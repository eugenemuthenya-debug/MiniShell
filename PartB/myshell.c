// The shell loop-we need to read what user types,ignores blanks and exits cleanly.
//gcc-->calls the GNU compiler collection, takes our source code, checks it for errors, translates into machine code and links it against Window system libraries
//Wall (Warn All)-->by default, the compiler will only warn about a few things, but with -Wall, it will warn about many more things that could be potential problems in our code.
//Wextra(Warn Extra)-->enables even stricter checks and warnings that -Wall leaves out
//-o myshell.exe -->tells the compiler to create the name of the compiled program as myshell.exe instead of the default a.exe
//myshell.c -->This is the input source file we write that gcc is compiling.
//The order it follows : Is Compiler [flags/options] [output target] [input files]


//We need our own header file for the function prototypes and constants
#include <windows.h> //Core Win32 API functions(CreateProcess, WaitForSingleObject, error codes)
#include <stdio.h> //We can get printf and fgets, fprintf
#include <stdlib.h>
#include <string.h> //we can get strlen, strcmp, strtok

//#define --> a preprocessor directive that defines a constant value or macro that can be used throughout the code.
//macros(MAX_LINE) --> are used to define functions or constants that can be reused throughout the code.
#define MAX_LINE 1024
#define MAX_ARGS 64

//For defining our error codes
void print_win32_error(const char *prefix) {
    //We grab the numeric error code from the Win32 API call that failed
    //GetLastError()-->retrieves the calling thread's last-error code value. The last-error code is maintained on a per-thread basis. Multiple threads do not overwrite each other's last-error code.
    DWORD error_code = GetLastError();
    LPSTR msg_buf = NULL;

    /*Ask windows for a description of the error*/
    FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | //Windows allocates the text buffer
        FORMAT_MESSAGE_FROM_SYSTEM |   //Search standard system error messages for the error code
        FORMAT_MESSAGE_IGNORE_INSERTS, //Ignore any inserts in the message string
        NULL, //No additional message source
        error_code, //The error code we want to look up
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), // Use the default language for the system
        (LPSTR)&msg_buf, //Pointer to the buffer that will receive the message string
        0, //The size of the buffer is determined by the system, so we pass 0 to let it allocate the necessary space
        NULL //No extra arguments.
    );


//Print the message and free the memory windows allocated fro the message
    if (msg_buf != NULL){
        fprintf(stderr, "%s(Error:%lu): %s",prefix, error_code,msg_buf);
        LocalFree(msg_buf); //Free the memory allocated by FormatMessageA
    } else{
        fprintf(stderr, "%s(Error %lu)\n",prefix,error_code);
    }
}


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
        // if (strcmp(line,"exit") == 0){
        //     break; //exit the loop if user typed "exit"
        // }
        // printf("You typed: %s\n",line);

        // In the event that the user types a command, we will need to read the line and splits into a program name and arguments.
        //
        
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
        /*Windows tracks the current working directory per-process, so running cd in a child process would only change the child's directory before it exits.*/
        if (strcmp(args[0],"cd") == 0){
            if (argc < 2 ){
                fprintf(stderr,"Usage: cd <directory>\n");
            } else if (!SetCurrentDirectoryA(args[1])) {
                print_win32_error("cd failed");
            }
            continue; //skip to the next iteration of the loop after changing directory
        }

        //Temp testing
        // printf("Parsed argc = %d:\n", argc);
        // for (int i = 0; i <argc; i++){
        //     printf(" args[%d] = \"%s\"\n", i, args[i]);
        // }

        //Rebuild thecommand line string from the args array to pass to CreateProcessA
        //This glues our split args[] words back together into a single string separated by spaces, which is what CreateProcessA expects.

        char cmd_line[MAX_LINE];
        cmd_line[0] = '\0';
        for (int i = 0; i <argc; i++){
            if(i >0){
                strncat(cmd_line," ",sizeof(cmd_line) - strlen(cmd_line) -1);
                //strncat()-->appends a specified number of characters from one string to another, ensuring that the destination string does not exceed its allocated size. In this case, it appends a space character to cmd_line, but only if it's not the first argument (i > 0). The size parameter ensures that we don't overflow the cmd_line buffer by calculating the remaining space available in cmd_line (sizeof(cmd_line) - strlen(cmd_line) - 1).
            }
            strncat(cmd_line, args[i], sizeof(cmd_line) - strlen(cmd_line) -1);
        }

        //prepare the STARTUPINFO and PROCESS_INFORMATION
        //STARTUPINFO-->tells windows how to set up the child process, like whether to show a window or not.
        //PROCESS_INFORMATION-->holds information about the newly created process, like its process ID's ,thread handle and process's handle.
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si)); //initialize the STARTUPINFO structure to zero
        si.cb = sizeof(si); //set the size of the STARTUPINFO structure in .cb
        ZeroMemory(&pi, sizeof(pi)); //initialize the PROCESS_INFORMATION structure to zero

        //Launch the external program using CreateProcessA
        BOOL started = CreateProcessA(
            NULL,//lpApplicationNAme: NULL = search PATH for the executable file name in cmd_line
            cmd_line, //lpCommandLine: the command line string to execute must be writable char array, not a string literal
            NULL, //lpProcessAttributes: NULL = default security attributes
            NULL,  //lpThreadAttributes: NULL = default security attributes
            FALSE, //bInheritHandles: FALSE = child process does not inherit handles yet( need in Part C )
            0, //dwCreationFlags: 0 = default creation flags
            NULL, //lpEnvironment: NULL = inherit,use parent's environment(including PATH)
            NULL, //lpCurrentDirectory: NULL = inherit parent's current directory
            &si, //lpStartupInfo: pointer to startup info structure
            &pi //lpProcessInformation: pointer to process information structure
        );
        if(!started){
            print_win32_error("Failed to start program");
            continue; //skip to the next iteration of the loop if CreateProcessA fails.

        }

        //Wait for child process to finish using WaitForSingleObject
        /*This puts myshell.exe to sleep until the child process finishes*/
        WaitForSingleObject(pi.hProcess, INFINITE); //Wait indefinitely for the child process to finish.

        //Retrieve the exit code of the child process using GetExitCodeProcess and print if non-zero
        //0-->indicates successful execution and any non-zero value indicates an error.
        DWORD exit_code = 0;
        if (GetExitCodeProcess(pi.hProcess, &exit_code) && exit_code !=0){
            printf("Process exited with code %lu\n", exit_code);

        }

        //Close the handles to the child process and thread to prevent resource leaks
        //Even after a process finishes, its resources are not automatically released until the handles are closed.
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

    }
    return 0; //return 0 to indicate successful execution of program
}
//When testing step 2, we noticed an error called Error 2 -->this means [ERROR FILE NOT FOUND]
//This means that there are countless of error codes we will run into when we start executing programs and we will need to handle them gracefully.
