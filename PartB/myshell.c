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

/*Keeping track of background jobs(cmd &) without leaking handles and keeping myshell.exe alive when we press (Ctrl + C)*/
//Background job table(BgJob, bg_jobs, bg_count)
#define MAX_BG_JOBS 64 //define max background jobs


//this is our custom data type that handles two pieces of info: a process's handle and its process ID
typedef struct {
    HANDLE hProcess;
    DWORD pid;
} BgJob;

static BgJob bg_jobs[MAX_BG_JOBS]; //bg_jobs :fixed size array that can hold upto 64 running backgrnd jobs
static int bg_count = 0; //bg_count : tracks how many background jobs are currently in tha array
//this acts like a notepad for active background jobs, we can later looked at every saved hProcess to see which ones finished print their pid and call, CloseHandle()
BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT) {
        return TRUE; //TRUE = handled; do NOT kill myshell.exe
    }
    return FALSE; //Let windows handle other events(closing windows)
}
//This one handles Ctrl+C or any console control event
//Pressing Ctrl+C -->windows terminates every process attached to that console window even myshell.exe

//Non-blocking checker
void check_bg_jobs(void) {
    for (int i = 0; i < bg_count;) {
        DWORD status = WaitForSingleObject(bg_jobs[i].hProcess,0); //0-->is the timeout in milliseconds.
        if (status == WAIT_OBJECT_0) {
            DWORD exit_code = 0;
            GetExitCodeProcess(bg_jobs[i].hProcess, &exit_code);
            printf("[background done] pid %lu exited with code %lu\n",
            bg_jobs[i].pid, exit_code);
            //CloseHandle(bg_jobs[i].hProcess);

            //Compact the table by moving the last job into the empty slot
            bg_jobs[i] = bg_jobs[bg_count - 1];
            bg_count--;
        }   else {
            i++; //Still running(WAIT_TIMEOUT) - move to the next job
        }
    }
}
// if it returns WAIT_OBJECT_0 = PROCESS FINISHED
/*When status == WAIT_OBJECT_0 , we grab its exit code with GetExitCOdeProcess(),
print[background done] pid .... exited with code...,
and call CloseHAndle--> free the windows kernel project*/
//if it returns WAIT_TIMEOUT = STILL RUNNING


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

    /*Helper: opens a file with an inheritable handle for redirection*/
                 HANDLE open_redirect_file(const char *filename, int mode){
                    /*
                    mode: 0 = input (<) read the existing file
                    mode: 1 = output (>) create new or overwrite existing file
                    mode: 2 = append (>>) open existing file or create new file 
                    */
                    SECURITY_ATTRIBUTES sa;
                    sa.nLength = sizeof(sa);
                    sa.lpSecurityDescriptor = NULL;
                    sa.bInheritHandle = TRUE; //allows child to inherit the handle to the file for redirection

                    DWORD access = (mode ==0) ? GENERIC_READ : GENERIC_WRITE; //set access mode based on the mode of parameter;
                    DWORD creation = (mode ==0) ? OPEN_EXISTING : (mode ==1) ? CREATE_ALWAYS : OPEN_ALWAYS; //set creation disposition based on the mode parameter.

                    HANDLE hfile = CreateFileA(
                        filename, //lpFilename: name of the file to create or open
                        access, //dwDesiredAccess: access mode(read or write file)
                        FILE_SHARE_READ | FILE_SHARE_WRITE, //dwShareMode: allow other processes to read/write the file while we have it open.
                        &sa, //lpSecurityAttributes: pointer to security attributes structure
                        creation, //dwCreationDisposition: action to take if file exists or not
                        FILE_ATTRIBUTE_NORMAL, //dwFlagsAndAttributes: normal file attributes
                        NULL //hTemplateFile: handle to a template file, not used here

                    );
                    if (hfile == INVALID_HANDLE_VALUE){
                        print_win32_error("Failed to open redirect file");
                        return INVALID_HANDLE_VALUE; //return invalid handle value to indicate failure.

                    }
                    /*For append (>>) , move the file pointer to the very end*/
                    if (mode ==2) {
                        SetFilePointer(hfile, 0, NULL, FILE_END); //move the file pointer to the end of the file for appending 
                    }
                    return hfile; //return the handle to the append file for redirection

                }

                /*Rebuilds a command string from args[] and runs it with optional custom stdin/ stdout handles */
                BOOL start_process(char *args[], int argc, HANDLE hIn, HANDLE hOut, DWORD creation_flags ,PROCESS_INFORMATION *pi){
                    char cmd_line[MAX_LINE];
                    cmd_line[0] = '\0';
                    for (int i = 0; i < argc; i++) {
                        if (i > 0) {
                            strncat(cmd_line, " ", sizeof(cmd_line) - strlen(cmd_line) - 1);

                        }
                        strncat(cmd_line, args[i], sizeof(cmd_line) -strlen(cmd_line) -1);
                    }
                    STARTUPINFOA si;
                    ZeroMemory(&si, sizeof(si));
                    si.cb = sizeof(si);
                    si.dwFlags = STARTF_USESTDHANDLES; //Tell windows to use the handles below
                    si.hStdInput = (hIn != INVALID_HANDLE_VALUE) ? hIn : GetStdHandle(STD_INPUT_HANDLE);
                    si.hStdOutput = (hOut != INVALID_HANDLE_VALUE) ? hOut : GetStdHandle(STD_OUTPUT_HANDLE);
                    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);

                    ZeroMemory(pi, sizeof(*pi));

                    /*Notice bInheritHandles is now True so the child receives hStdInput / hStdOutput*/
                    BOOL started = CreateProcessA(
                        NULL,
                        cmd_line,
                        NULL,
                        NULL,
                        TRUE,
                        creation_flags,
                        NULL,
                        NULL,
                        &si,
                        pi
                    );
                    if (!started){
                        print_win32_error("Failed to start program");
                    }
                    return started;
                }


int main(void){
    char line[MAX_LINE];
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);
    //we turn on our console ctrl handler with Windows once when the shell starts up.
    //passing TRUE--> add this handler
    //passing FALSE --> would remove it

    while (1) {
        check_bg_jobs();
        //Every time the shell is abt to print a fresh prompt, it peeks at bg_jobs[] using WaitForSingleObject(h, 0)-->if any background command finished while we were busy, it prints[background done] pid ... exited with code..., close the handle and cleans up the slot right b4 we type our next cmd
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


        /*WE REPLACE OUR ORIGINAL CODE THAT WAS USED IN PART B
        THIS IS BECAUSE IT ASSUMED EVERY INPUT LINE WAS A SINGLE COMMAND TALKING DIRECTLY TO THE CONSOLE WINDOW 
        THE NEXT PART; PART C:
        A  SINGLE LINE CAN NOW BE TWO COMMANDS CONNECTED BY A PIPE(|) OR A COMMAND WHOSE I/O IS REROUTED TO A FILE. */
        //--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- 
        // char *args[MAX_ARGS];
        // int argc = 0;
        // //argc-->is a variable that will hold the number of arguments passed to the shell.
        // char *token = strtok(line," \t");
        // //strtok(string tokenize)-->searches (line) for spaces and tabs and it overwrites that space character in memory with a null terminator('\0') and hands back a pointer to start of the word.
        // while (token != NULL && argc < MAX_ARGS -1){
        //     args[argc++] = token; //store the token in the args array and increment argc
        //     token = strtok(NULL," \t"); //get the next token
        // }
        // args[argc] = NULL; //null terminates the args array indicating end of arguments

        // // ignore white space
        // if (argc == 0){
        //     continue; //skip all spaces and return null and jumps to the top of while (1)
        // }

        // //handling built in commands like "cd" and "exit"
        // if (strcmp(args[0],"exit") == 0){
        //     break;
        //     //strcmp()-->compares the first argument(args[0]) with the string "exit" and if they are equal, it returns 0 and we break out of the loop to exit the shell.

        // }
        // /*Windows tracks the current working directory per-process, so running cd in a child process would only change the child's directory before it exits.*/
        // if (strcmp(args[0],"cd") == 0){
        //     if (argc < 2 ){
        //         fprintf(stderr,"Usage: cd <directory>\n");
        //     } else if (!SetCurrentDirectoryA(args[1])) {
        //         print_win32_error("cd failed");

        //     //skip to the next iteration of the loop after changing directory
        // }
        //       continue;          
        //     }
            

        // //Temp testing
        // // printf("Parsed argc = %d:\n", argc);
        // // for (int i = 0; i <argc; i++){
        // //     printf(" args[%d] = \"%s\"\n", i, args[i]);
        // // }

        // //Rebuild thecommand line string from the args array to pass to CreateProcessA
        // //This glues our split args[] words back together into a single string separated by spaces, which is what CreateProcessA expects.

        // char cmd_line[MAX_LINE];
        // cmd_line[0] = '\0';
        // for (int i = 0; i <argc; i++){
        //     if(i >0){
        //         strncat(cmd_line," ",sizeof(cmd_line) - strlen(cmd_line) -1);
        //         //strncat()-->appends a specified number of characters from one string to another, ensuring that the destination string does not exceed its allocated size. In this case, it appends a space character to cmd_line, but only if it's not the first argument (i > 0). The size parameter ensures that we don't overflow the cmd_line buffer by calculating the remaining space available in cmd_line (sizeof(cmd_line) - strlen(cmd_line) - 1).
        //     }
        //     strncat(cmd_line, args[i], sizeof(cmd_line) - strlen(cmd_line) -1);
        // }

        // //prepare the STARTUPINFO and PROCESS_INFORMATION
        // //STARTUPINFO-->tells windows how to set up the child process, like whether to show a window or not.
        // //PROCESS_INFORMATION-->holds information about the newly created process, like its process ID's ,thread handle and process's handle.
        // STARTUPINFOA si;
        // PROCESS_INFORMATION pi;
        // ZeroMemory(&si, sizeof(si)); //initialize the STARTUPINFO structure to zero
        // si.cb = sizeof(si); //set the size of the STARTUPINFO structure in .cb
        // ZeroMemory(&pi, sizeof(pi)); //initialize the PROCESS_INFORMATION structure to zero

        // //Launch the external program using CreateProcessA
        // BOOL started = CreateProcessA(
        //     NULL,//lpApplicationNAme: NULL = search PATH for the executable file name in cmd_line
        //     cmd_line, //lpCommandLine: the command line string to execute must be writable char array, not a string literal
        //     NULL, //lpProcessAttributes: NULL = default security attributes
        //     NULL,  //lpThreadAttributes: NULL = default security attributes
        //     FALSE, //bInheritHandles: FALSE = child process does not inherit handles yet( need in Part C )
        //     0, //dwCreationFlags: 0 = default creation flags
        //     NULL, //lpEnvironment: NULL = inherit,use parent's environment(including PATH)
        //     NULL, //lpCurrentDirectory: NULL = inherit parent's current directory
        //     &si, //lpStartupInfo: pointer to startup info structure
        //     &pi //lpProcessInformation: pointer to process information structure
        // );
        // if(!started){
        //     print_win32_error("Failed to start program");
        //     continue; //skip to the next iteration of the loop if CreateProcessA fails.

        // }

        // //Wait for child process to finish using WaitForSingleObject
        // /*This puts myshell.exe to sleep until the child process finishes*/
        // WaitForSingleObject(pi.hProcess, INFINITE); //Wait indefinitely for the child process to finish.

        // //Retrieve the exit code of the child process using GetExitCodeProcess and print if non-zero
        // //0-->indicates successful execution and any non-zero value indicates an error.
        // DWORD exit_code = 0;
        // if (GetExitCodeProcess(pi.hProcess, &exit_code) && exit_code !=0){
        //     printf("Process exited with code %lu\n", exit_code);

        // }

        // //Close the handles to the child process and thread to prevent resource leaks
        // //Even after a process finishes, its resources are not automatically released until the handles are closed.
        // CloseHandle(pi.hProcess);
        // CloseHandle(pi.hThread);
        //---------------------------------------------------------------------------------------------------------------------------------


        /*OUR REPLACEMENT CODE FOR PART C*/
        /* We check if the line of code contains single pipe (|)*/
        /* *pipe_pos = '\0' :Overwrites the (|) character in memory with a null terminator.Instantly turning one string("tasklist | findstr myshell") 
        into two  separate  C strings ("tasklist " and " findstr myshell")*/
        char *pipe_pos = strchr(line, '|');
        if (pipe_pos != NULL) {
            *pipe_pos = '\0'; //cut the line into two separate C strings
            char *left_str = line; //Everything before '|'
            char *right_str = pipe_pos + 1; //Everything after '|'

            //Parse left command into left_args[]
            char *left_args[MAX_ARGS]; //we create our pointer for the left args
            int left_argc = 0;
            char *tok = strtok(left_str, " \t");
            //strtok(string tokenize)-->searches (line) for spaces and tabs and it overwrites that space character in memory with a null terminator('\0') and hands back a pointer to start of the word.
            while (tok !=NULL && left_argc < MAX_ARGS -1) {
                left_args[left_argc++] = tok;
                tok = strtok(NULL, " \t");
            }
            left_args[left_argc] = NULL;

            //Parse right command into right_args[]
            char *right_args[MAX_ARGS]; // we create our pointer for our right args
            int right_argc = 0; //we create our right arg counter & initialize to 0
            tok = strtok(right_str, " \t");
            while (tok != NULL && right_argc < MAX_ARGS -1){
                right_args[right_argc++] = tok;
                tok = strtok(NULL, " \t");
            }
            right_args[right_argc] = NULL;
            
            if (left_argc == 0 || right_argc == 0) {
                fprintf(stderr, "Usage: cmd1 | cmd2\n");
                continue;
            }

            // We create  anonymous pipe with inheritable handles
            SECURITY_ATTRIBUTES sa;
            sa.nLength = sizeof(sa);
            sa.lpSecurityDescriptor = NULL;
            sa.bInheritHandle = TRUE;
            //This makes it possible two child processes to inherit those handles

            HANDLE read_end = INVALID_HANDLE_VALUE;
            HANDLE write_end = INVALID_HANDLE_VALUE;
            if(!CreatePipe(&read_end, &write_end, &sa, 0)){ 
                //We ask  windows to create an in-memory one way channel
                //Whtever [left_cmd] writes into [write_end],[right_cmd] reads out of [read_cmd].

                print_win32_error("CreatePipe failed");
                continue;
            }

            //Left command writes its stdout into write_end
            PROCESS_INFORMATION pi1;
            BOOL ok1 = start_process(left_args, left_argc, INVALID_HANDLE_VALUE, write_end, 0, &pi1);

            //Right command reads its stdin from read_end
            PROCESS_INFORMATION pi2;
            BOOL ok2 = start_process (right_args, right_argc, read_end, INVALID_HANDLE_VALUE, 0, &pi2);

            //Close parent's copies of both pipe ends immediately!
            //Windows only sends an End-Of_File(EOF) signal to right_cmd when all handles to write_end are closed
            //After left_cmd exists and closes its copy , shell(myshell.exe) still holds its own copy
            //If we forget CloseHandle(write_end) b4 WaitForSingleObject, right_cmd hangs forever waiting for more input
            CloseHandle(read_end);
            CloseHandle(write_end);

            if(ok1) {
                WaitForSingleObject(pi1.hProcess, INFINITE);
                CloseHandle(pi1.hProcess);
                CloseHandle(pi1.hThread);
            }
            if (ok2) {
                WaitForSingleObject(pi2.hProcess, INFINITE);
                DWORD exit_code = 0;
                if (GetExitCodeProcess(pi2.hProcess, &exit_code) && exit_code != 0) {
                    printf("Process exited with code %lu\n",exit_code);

                }
                CloseHandle(pi2.hProcess);
                CloseHandle(pi2.hThread);
            }
            continue; //Done handling the pipe command now jump to next prompt

        }

        /*Redirecting parsing, this one runs if there is no (|)*/
        //We detect <,> or >>
        char *args[MAX_ARGS];
        int argc = 0;
        HANDLE hIn = INVALID_HANDLE_VALUE;
        HANDLE hOut = INVALID_HANDLE_VALUE;
        BOOL redir_error = FALSE;

        char *token = strtok(line, " \t");
        while (token != NULL) {
            if (strcmp(token, "<") == 0) {
                token = strtok(NULL, " \t");
                if (token == NULL) {
                    fprintf(stderr, "Syntax error: missing input file after '<'\n");
                    redir_error = TRUE;
                    break;

                }
                hIn = open_redirect_file(token, 0); // read existing file
                if (hIn == INVALID_HANDLE_VALUE) {
                    redir_error = TRUE;
                    break;
                    }
                } else if(strcmp(token, ">") == 0) {
                    token = strtok(NULL, " \t");
                    if (token == NULL) {
                        fprintf(stderr, "Syntax error: missing output file after '>'\n");
                        redir_error = TRUE;
                        break;
                    }
                    hOut = open_redirect_file(token, 1); //create/overwrite the file
                    if (hOut == INVALID_HANDLE_VALUE) {
                        redir_error = TRUE;
                        break;
                    }
                    
                } else if (strcmp(token, ">>") == 0) {
                    token = strtok(NULL, " \t");
                    if (token == NULL) {
                        fprintf(stderr,"Syntax error: missing output file after '>>'\n");
                        redir_error = TRUE;
                        break;
                    }
                    hOut = open_redirect_file(token, 2); //append at end
                    if (hOut == INVALID_HANDLE_VALUE) {
                        redir_error = TRUE;
                        break;
                    }
                }else if (argc < MAX_ARGS - 1) {
                    args[argc++] = token; //Normal command or argument
                }
                token = strtok(NULL, " \t"); //without the spaces,(whoami > out.txt) won't split on spaces proper

            }
            args[argc] = NULL;
            BOOL run_in_bg = FALSE;
            if (argc > 0 && strcmp(args[argc -1], "&")== 0) {
                run_in_bg = TRUE;
                args[--argc] = NULL;
                /*we check the very last word typed by user, if it meets our condition
                we overwrite the last slot with null and shrink argc by 1 .*/

                
            }

            //Cleaning up any opened handles if there was a redirection error on command
            if (redir_error || argc == 0) {
                if( hIn != INVALID_HANDLE_VALUE) CloseHandle(hIn);
                if(hOut != INVALID_HANDLE_VALUE) CloseHandle(hOut);
                continue;
            }

            //Built-ins(exit/cd) and launching with start_process()
            if (strcmp(args[0], "exit") == 0) {
                if(hIn != INVALID_HANDLE_VALUE) CloseHandle(hIn);
                if(hOut != INVALID_HANDLE_VALUE) CloseHandle(hOut);
                break;
        }
        if(strcmp(args[0], "cd")== 0) {
            if (argc <2 ) {
                fprintf(stderr, "Usage: cd <directory>\n");
            } else if (!SetCurrentDirectoryA(args[1])) {
                print_win32_error("cd failed");
            }
            if (hIn != INVALID_HANDLE_VALUE) CloseHandle(hIn);
            if (hOut != INVALID_HANDLE_VALUE) CloseHandle(hOut);
            continue;
        }

        //Create_new_process_group : for bg_jobs so Ctrl+c won't reach
        DWORD flags = run_in_bg ? CREATE_NEW_PROCESS_GROUP : 0 ;
        //Launch the command using our Part C helper(inherits hIn / hOut)
        PROCESS_INFORMATION pi;
        BOOL started = start_process(args, argc, hIn, hOut, flags, &pi);

        //Always close the parent shell's copies of redirected file handles
        if (hIn != INVALID_HANDLE_VALUE) CloseHandle(hIn);
        if (hOut != INVALID_HANDLE_VALUE) CloseHandle(hOut);

        if(!started) {
            continue;
        }
        //WaitForSingleObject(pi.hProcess, INFINITE);
        if (run_in_bg) {
            printf("[background] pid %lu\n", pi.dwProcessId);
            if (bg_count < MAX_BG_JOBS) {
                bg_jobs[bg_count].hProcess = pi.hProcess;
                bg_jobs[bg_count].pid = pi.dwProcessId;
                bg_count++;
            } else {
                fprintf(stderr,"Warning: Background job table full; handle closed\n");
                CloseHandle(pi.hProcess);
            }
            //Close thread handle immediately - we only need hProcess to wait
            CloseHandle(pi.hThread);
        } else{
            WaitForSingleObject(pi.hProcess, INFINITE);

            DWORD exit_code = 0;
            if (GetExitCodeProcess(pi.hProcess, &exit_code) && exit_code != 0) {
            printf("Process exited with code %lu\n", exit_code);
        }
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);

        }

       

    }
    return 0; //return 0 to indicate successful execution of program
}
//When testing step 2, we noticed an error called Error 2 -->this means [ERROR FILE NOT FOUND]
//This means that there are countless of error codes we will run into when we start executing programs and we will need to handle them gracefully.
