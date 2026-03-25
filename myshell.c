#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>

void myPrint(char *msg) {
    write(STDOUT_FILENO, msg, strlen(msg));
}

void printError() {
    myPrint("An error has occurred\n");
}


int getArgCount(char *str) {
    int count = 0;
    char *save_ptr;

    char *argument = strtok_r(str," \n\t+>",&save_ptr);
    while (argument != NULL) {
        count ++;
        argument = strtok_r(NULL," \n\t+>",&save_ptr); //;
    }
    return count;
}

int transfer(int src, int dest) {
    int bytes_read, bytes_written;
    char buffer[512];
    bytes_read = read(src,buffer,512);
    while(bytes_read > 0) {
        bytes_written = write(dest,buffer,bytes_read);
        if (bytes_written < bytes_read) {   
            return -1;
        }
        bytes_read = read(src,buffer,512);
    }

    if (bytes_read == -1) {
        return -1;
    }
    return 0;
}

void runCommand(char *command) {
    bool redirects = strchr(command, (int) '>') != NULL;
    bool append = (strstr(command, ">+") != NULL);

    if (redirects) {
        if (strchr(command, (int) '>') != strrchr(command, (int) '>')) {
            //we have multiple redirects, so it's invalid
            printError();
            return;
        }

        char *end_of_string = strdup(strrchr(command, (int) '>'));
        char *ptr = end_of_string;
        if (getArgCount(end_of_string) != 1) {
            //we can only have one arg after a redirect. No less no more
            free(ptr);
            printError();
            return;
        }
    }

    char *count_string = strdup(command);
    int arg_count = getArgCount(count_string);
    free(count_string);

    if (arg_count == 0) {
        //no args to run (empty line), so return
        return;
    } 

    if (redirects && arg_count == 1) {
        //we don't have 1 or more args in front of redirection
        printError();
        return;
    }
    //if (redirects) {arg_count -= 1;}

    char *args[arg_count+1]; //last element in array must be null, 1st is program name
    char *save_ptr;
    char *argument = strtok_r(command," \n\t+>",&save_ptr);
    for (int index = 0; index < arg_count; index++) {
        args[index] = argument;
        argument = strtok_r(NULL," \n\t+>",&save_ptr);
    }
    //finished adding args to list, so now add null at end
    args[arg_count] = NULL;

    if (strcmp(args[0],"exit") == 0) {
        if (redirects || arg_count > 1) {
            printError();
        } else {
            exit(0);
        }
    } else if (strcmp(args[0],"pwd") == 0) {
        if (redirects || arg_count > 1) {
            printError();
        } else {
            char *cwd = NULL;
            cwd = getcwd(cwd,0);
            myPrint(strcat(cwd,"\n"));
        }
        
    } else if (strcmp(args[0],"cd") == 0) {
        if (redirects || arg_count > 2) {
            printError();
        } else {
            char *path = NULL;
            if (arg_count == 2) {
                path = args[1];
            } else {
                path = getenv("HOME");
            }

            if (path) {
                int success = chdir(strtok(path," \n\t"));
                if (success != 0) {
                    printError();
                }

            } else {
                printError();
            }

        }
    } else {
        //we want to create a new process

        
        
        char *file_name = NULL;
        int save_file;

        if (redirects) {
            file_name = args[arg_count-1];
        }

        if (append) {
            int original_file = open(file_name, O_RDWR, 0666);
            if (original_file < 0) {
                append = false;
            } else {
                char *temp_dir = "/tmp";
                save_file = open(temp_dir, O_RDWR | __O_TMPFILE | O_EXCL, 0666);
                if (save_file > 0) {
                    int result = transfer(original_file,save_file);
                    if (result == -1) {
                        // transfer failed
                        printError();
                        close(original_file);
                        close(save_file);
                        return;
                    }
                } else {
                    //cant open save file
                    printError();
                    close(original_file);
                    return;
                }
                
                
                close(original_file);
            }
        }

        int id = fork();
        if (id == -1) {
            //error
            printError();
        } else if (id != 0) {
            //we are the parent, wait for child
            int termination_status;
            waitpid(id,&termination_status,WUNTRACED);
            if (append) {
                //we want to grab the info from file
                int updated_file = open(file_name,O_RDWR | O_APPEND,0666);
                if (updated_file != -1) {
                    lseek(save_file, 0, SEEK_SET);
                    int result = transfer(save_file, updated_file);
                    if (result == -1) {
                        //something went wrong
                        printError();
                    }   
                    close(updated_file);
                } 
                close(save_file);
            }

        } else {
            //we are the child process, execute program
            int file;
            if (redirects) {
                
                if (append) {
                    file = open(file_name, O_RDWR | O_TRUNC, 0666);
                } else {    
                    file = open(file_name, O_RDWR | O_CREAT | O_EXCL,0666);
                }
                if (file == -1) {
                    //failed to open file
                    printError();
                    exit(1);
                }
                dup2(file,STDOUT_FILENO);
                close(file);
                args[arg_count-1] = NULL;
            }
            execvp(args[0],args);
            //fn return implies it failed

            printError();
            exit(0);
        }
    }
}

