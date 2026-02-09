//Bee Bencze
//

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <stdint.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <pwd.h>
#include <grp.h>
#include <zlib.h>

#include "tarasaur-api.h"

#ifndef TRUE
# define TRUE 1
#endif //TRUE
#ifndef FALSE
# define FALSE 0
#endif //FALSE

#ifdef NOISY_DEBUG
# define NOISY_DEBUG_PRINT fprintf(stderr, "%s %s %d\n", __FILE__, __func__, __LINE__)
#else //NOISY DEBUG
# define NOISY_DEBUG_PRINT
#endif //NOISY_DEBUG

//void check_for_action(tarasaur_action_t action);

static int is_verbose = FALSE;

typedef struct drty_node{
    tarasaur_directory_t dir;
    struct drty_node *next;
} drty_node_t;

int main(int argc, char *argv[]){

    //FILE *ifile = stdin;
    //FILE *ofile = stdout;
    char *archive_name = NULL;

    int fd_archive; //archive
    char magic_comp[sizeof(TARASAUR_MAGIC_NUMBER)]; //buffer for comparing magic numbers
    uint16_t version_comp; //buffer for comparing version numbers
    tarasaur_directory_t drty_buf; //buffer for directories
    tarasaur_action_t action = ACTION_NONE; //action variable
    { //getopt handling
        int opt = 0;
        while ((opt = getopt(argc, argv, TARASAUR_OPTIONS)) != -1){
            switch(opt){
                case 'x':
                    //check_for_action(action);
                    action = ACTION_EXTRACT;
                    break;
                case 'c':
                    //check_for_action(action);
                    action = ACTION_CREATE;
                    break;
                case 't':
                    //check_for_action(action);
                    action = ACTION_TOC_SHORT;
                    break;
                case 'T':
                    //check_for_action(action);
                    action = ACTION_TOC_LONG;
                    break;
                case 'V':
                    //check_for_action(action);
                    action = ACTION_VALIDATE;
                    break;
                case 'f':
                    archive_name = optarg;
                    break;
                case 'h':
                    fprintf(stdout, "Usage: tarasaur -[cxtTVf:vh] archive-file file...\n"
                                    "\t-c           create a new archive file\n"
                                    "\t-x           extract members from an existing archive file\n"
                                    "\t-t           short table of contents of archive file\n"
                                    "\t-T           long table of contents of archive file\n"
                                    "\t-V           validate the checksum/hash values\n"
                                    "\t-f filename  name of archive file to use\n"
                                    "\t-v           verbose output\n"
                                    "\t-h           show help text\n");
                    exit(EXIT_SUCCESS);
                    break;
                case 'v':
                    is_verbose = TRUE;
                    break;
                default:
                    fprintf(stderr, "Unknown option provided. Use -h to see valid options\n");
                    exit(TARASAUR_ERR_INVALID_OPTION);
                    break;
            }
        }
    }

    //check for no action provided
    if(action == ACTION_NONE){
        fprintf(stderr, "no action given\n");
        exit(TARASAUR_ERR_NO_ACTION);
    }

    //check for a filename for actions that need a filename
    if((action == ACTION_TOC_LONG || action == ACTION_TOC_SHORT) && archive_name == NULL){
        fprintf(stderr, "No filename provided for TOC\n");
        exit(TARASAUR_ERR_TOC);
    }
    
    //check for a filename with validate
    if(action == ACTION_VALIDATE && archive_name == NULL){
        fprintf(stderr, "No file given to validate\n");
        exit(TARASAUR_ERR_VALIDATE);
    }
    if(is_verbose == TRUE){
        fprintf(stderr, "Starting processing, action to be completed: ");
        if(action == ACTION_VALIDATE){fprintf(stderr, "VALIDATE archive files\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n");}
        else if(action == ACTION_TOC_LONG || action == ACTION_TOC_SHORT){fprintf(stderr, "print TABLE OF CONTENTS for archive\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n");}
        else if(action == ACTION_EXTRACT){fprintf(stderr, "EXTRACT archive contents\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n");}
        else if(action == ACTION_CREATE){fprintf(stderr, "CREATE archive with provided files\n=-=-=-=-=-=-=-=-=-=-=-=-=-=-=\n");}
    }

    //open file
    if(action == ACTION_CREATE){  
        int first_file = optind; //get first file name
        uint32_t num_members = argc - first_file; //get the number of member files provided
        //ssize_t bytes_read = 0; 
        int fd_file = 0; //name of current member file
        uint16_t version = TARASAUR_VERSION; //version buffer
        uInt crc_data_file = 0; 
        tarasaur_directory_t tmpdir;
        drty_node_t *node; //node for linked list
        drty_node_t *head = NULL; //head node
        drty_node_t *tail = NULL; //tail node
        drty_node_t *cur; //current node pointer for writing loop and deletion
        ssize_t n; //bytes read while writing metadata
        uint8_t data_buf[64 * 1024]; //big buffer
        uint64_t curr_off = 0; //offset


        //set input/output to stdin andstdout if no filename provided
        if(archive_name == NULL || strcmp(archive_name, "-") == 0){
            if(action == ACTION_CREATE){
                fd_archive = STDOUT_FILENO;
            }else{
                fd_archive = STDIN_FILENO;
            }
        }else{
            //open archive file, create if doesn't exist, truncate if exists
            fd_archive = open(archive_name, O_WRONLY | O_CREAT | O_TRUNC, 0664);
        }
        if(fd_archive == -1){
            fprintf(stderr, "Failed to open archive file for writing\n");
            exit(TARASAUR_ERR_CREATE);
        }

        //=-=-=-=-=-=-=-=-=-=-=
        //Write header to file
        //=-=-=-=-=-=-=-=-=-=-=
        //write magic number
        if(write(fd_archive, TARASAUR_MAGIC_NUMBER, strlen(TARASAUR_MAGIC_NUMBER)) != strlen(TARASAUR_MAGIC_NUMBER)){
            fprintf(stderr, "Failed Writing Magic Number\n");
            exit(TARASAUR_ERR_CREATE);
        }

        //write version number
        if(write(fd_archive, &version, sizeof(version)) != sizeof(version)){
            fprintf(stderr, "Failed Writing Tarasaur Version\n");
            exit(TARASAUR_ERR_CREATE);
        }

        //write number of members
        if(write(fd_archive, &num_members, sizeof(num_members)) != sizeof(num_members)){
            fprintf(stderr, "Failed Writing number of members\n");
            exit(TARASAUR_ERR_CREATE);
        }

        curr_off += (strlen(TARASAUR_MAGIC_NUMBER) + sizeof(version) + sizeof(num_members)); //set offset


        //=-=-=-=-=-=-=-=-=-=
        //main creation loop
        //=-=-=-=-=-=-=-=-=-=
        if(is_verbose == TRUE){
                fprintf(stderr, "Now writing data to archive\n");
        }
        for(uint32_t i = 0; i < num_members; i++){
            const char *filename = argv[first_file + i]; //sets filename
            uint64_t file_size = 0; //file size
            
            //stat current file
            struct stat st;
            if(stat(filename, &st) < 0){
                fprintf(stderr, "stat failed for \"%s\" %s\n",filename, strerror(errno));
                exit(EXIT_FAILURE);
            }
            
            //open file
            fd_file = open(filename, O_RDONLY);
            if(fd_file < 0){
                fprintf(stderr, "Failed to open file \"%s\"\n", filename);
                exit(EXIT_FAILURE);
            }     

            node = malloc(sizeof(*node)); //allocate memory for node
            memset(node, 0, sizeof(*node)); //set node memory to 0
            node->next = NULL; //set next pointer for node to NULL
            if (head == NULL) { //make head node if none
                head = node;
                tail = node;
            } else { //insert node at end of linked list
                tail->next = node;
                tail = node;
            }
            //copy data to node
            strncpy(node->dir.name, filename, TARASAUR_MAX_NAME_LEN); 
            if(is_verbose == TRUE){
                fprintf(stderr, "\tFile name: %s\n", filename);
            }
            node->dir.size = st.st_size;
            if(is_verbose == TRUE){
                fprintf(stderr, "\t\tFile size: %ld\n", st.st_size);
            }
            node->dir.mode = st.st_mode;
            node->dir.uid = st.st_uid;
            node->dir.gid = st.st_gid;
            node->dir.atime.tv_sec = st.st_atim.tv_sec;
            node->dir.mtime.tv_sec = st.st_mtim.tv_sec;
            node->dir.atime.tv_nsec = st.st_atim.tv_nsec;
            node->dir.mtime.tv_nsec = st.st_mtim.tv_nsec;
            file_size = st.st_size;
            node->dir.data_offset = curr_off + sizeof(uint64_t);

            //write size of file to archive
            if(write(fd_archive, &file_size, sizeof(file_size)) != sizeof(file_size)){
                fprintf(stderr, "Error writing file size for file: \"%s\"\n", filename);
                exit(TARASAUR_ERR_CREATE);
            }
            curr_off += sizeof(file_size); //update offset

            crc_data_file = crc32(0L, Z_NULL, 0); //calculate crc32 data
            //write file data to archive
            while((n = read(fd_file, data_buf, sizeof(data_buf))) > 0){
                write(fd_archive, data_buf, n);
                curr_off += n; //update offset
                crc_data_file = crc32(crc_data_file, data_buf, n); 
            }
            close(fd_file); //close file
            

            // Compute CRC32 for directory header
            memset(&tmpdir, 0, sizeof(tmpdir)); //set tmpdir memory to 0
            memcpy(&tmpdir, &node->dir, sizeof(tmpdir)); //copy directory to temporary
            //zero crc values
            tmpdir.crc32_header = 0; 
            tmpdir.crc32_data = 0; 
            //calculate and set crc32 header
            node->dir.crc32_header = crc32(0L, (Bytef *)&tmpdir, sizeof(tmpdir));
            node->dir.crc32_data = crc_data_file;
        }

        for(cur = head; cur; cur = cur->next) {
            tarasaur_directory_t hdr_tmp = cur->dir;
            hdr_tmp.crc32_header = 0;
            hdr_tmp.crc32_data = 0;

            cur->dir.crc32_header = crc32(0L, (Bytef *)&hdr_tmp, sizeof(hdr_tmp));
        }

        //write metadata to archive
        for (cur = head; cur; cur = cur->next) {
            if (write(fd_archive, &cur->dir, sizeof(cur->dir))
                != sizeof(tarasaur_directory_t)) {
                perror("write directory");
                exit(TARASAUR_ERR_CREATE);
            }
        }

        //free data for linked list
        cur = head;
        while (cur){
            drty_node_t *next = cur->next;
            free(cur);
            cur = next;
        }
        close(fd_archive);
        if(is_verbose == TRUE){
            fprintf(stderr, "Finished creating archive file with %d files\n", num_members);
        }
        
    }else{ //READ ONLY CASES
        uint32_t members; // store number of members in archive
        size_t member_size; //value for storing member sizes

        //open the archive
        if(is_verbose == TRUE){
            fprintf(stderr, "\nOpening provided archive...\n");
        }
        if(archive_name == NULL || strcmp(archive_name, "-") == 0){
            fd_archive = STDIN_FILENO;
        }else{
            fd_archive = open(archive_name, O_RDONLY);
        }
        //verbose message for file open
        if(is_verbose == TRUE){
            fprintf(stderr, "Attempting to open archive...\n");
        }
        if(fd_archive == -1){
            fprintf(stderr, "Failed to open archive file for reading");
            exit(TARASAUR_ERR_CREATE);
        }

        
        //verbose message for Magic Number
        if(is_verbose == TRUE){
            fprintf(stderr, "Verifying Magic Number...\n");
        }
        //check Magic Number
        read(fd_archive, magic_comp, strlen(TARASAUR_MAGIC_NUMBER));
        if(memcmp(TARASAUR_MAGIC_NUMBER, magic_comp, strlen(TARASAUR_MAGIC_NUMBER)) != 0){
            fprintf(stderr, "File has an invalid Magic Number, please ensure it is a valid tarasaur archive\n");
            exit(TARASAUR_ERR_BAD_MAGIC);
        }

        //verbose message for version check
        if(is_verbose == TRUE){
            fprintf(stderr, "Verifying Tarasaur version in archive...\n");
        }
        //check for correct tarasaur version
        read(fd_archive, &version_comp, sizeof(version_comp));
        if(version_comp != TARASAUR_VERSION){
            fprintf(stderr, "This archive was made with an invalid version of Tarasaur\n");
            exit(TARASAUR_ERR_BAD_MAGIC);
        }
        
        read(fd_archive, &members, sizeof(members));
        /*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
          -                               Extract                                   -
          =-=-=-=-=-=-=-=-=-=-=-=-=-=-==-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-*/
        if(action == ACTION_EXTRACT){
            off_t archive_size = 0;
            off_t meta_off = 0;
            char name_buf[TARASAUR_MAX_NAME_LEN * 2] = {'\0'};
            uint8_t *data_buf = NULL;
            int out_fd = 0;
            ssize_t written = 0;


            archive_size = lseek(fd_archive, 0, SEEK_END);
            if(archive_size == -1){
                fprintf(stderr, "lseek failure getting archive size\n");
                exit(EXIT_FAILURE);
            }

            if(is_verbose == TRUE){
                fprintf(stderr, "\nFile looks good! Beginning Extraction...\n");
            }

            for(uint32_t i = 0; i < members; i++){
                meta_off = archive_size - (members * sizeof(tarasaur_directory_t)); //set metadata offset
                lseek(fd_archive, meta_off + (i * sizeof(tarasaur_directory_t)), SEEK_SET); //seek to end of current metadata

                //read directory
                if(read(fd_archive, &drty_buf, sizeof(drty_buf)) != sizeof(drty_buf)){ 
                    fprintf(stderr, "Failed to read directory for file: %d\n", i);
                    exit(TARASAUR_ERR_READ);
                }

                strncpy(name_buf, drty_buf.name, TARASAUR_MAX_NAME_LEN); //copy file name
                if(lseek(fd_archive, drty_buf.data_offset, SEEK_SET) == -1){ //update offset
                    fprintf(stderr, "error parsing file data\n");
                    exit(EXIT_FAILURE);
                }

                
                data_buf = malloc(drty_buf.size);//allocate memory for metadata
                if(!data_buf){ //ensure memory was allocated
                    fprintf(stderr, "Failed to allocate data:\n");
                    free(data_buf);
                    exit(TARASAUR_ERR_READ);
                }
                //read data from archive to metadata buffer
                if(read(fd_archive, data_buf, drty_buf.size) != (ssize_t)drty_buf.size){
                    fprintf(stderr, "Failed to read member size of file: %d\n", i);
                    free(data_buf);
                    exit(TARASAUR_ERR_READ);
                }

                //open/create file
                out_fd = open(name_buf, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if(out_fd == -1){
                    fprintf(stderr, "Error creating file: %s\n", name_buf);
                    free(data_buf);
                    exit(TARASAUR_ERR_EXTRACT);
                }

                //write metadata to output file/stdout
                written = write(out_fd, data_buf, drty_buf.size);
                if(written != (ssize_t)drty_buf.size){
                    fprintf(stderr, "Failed to write full data to file: %s\n", name_buf);
                    close(out_fd);
                    free(data_buf);
                    exit(TARASAUR_ERR_EXTRACT);
                }

                close(out_fd); //close file
                chmod(name_buf, drty_buf.mode); //set file permissions
                free(data_buf);      
                
            }

            if(is_verbose == TRUE){
                fprintf(stderr, "\nExtracted %d files, extraction completed...\n", members);
            }
        }

        /*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
          -                     TABLE OF CONTENTS                                   -
          =-=-=-=-=-=-=-=-=-=-=-=-=-=-==-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-*/
        //display short table of contents
        if(action == ACTION_TOC_SHORT || action == ACTION_TOC_LONG){
            struct passwd *pw = NULL;
            struct group *gr = NULL;
            char mode_str[11];
            

           

            //lseek through member data
            if(is_verbose){
                fprintf(stdout, "Reading archive file: \"%s\"\nTable of contents of tarannosaurus file: \"%s\" with %d members\n\n", archive_name, archive_name, members);
            }else{
                fprintf(stdout, "Table of contents of tarannosaurus file: \"%s\" with %d members\n", archive_name, members);
            }
            //read data for each member and seek past member data
            for(uint32_t i = 0; i < members; i++){
                if(read(fd_archive, &member_size, sizeof(member_size)) != sizeof(member_size)){
                    perror("Failed to read member size");
                    exit(TARASAUR_ERR_READ);
                }
                

                if(lseek(fd_archive, member_size, SEEK_CUR) == -1){
                    perror("Failed to skip member data");
                    exit(TARASAUR_ERR_READ);
                }
            }

            //read directories from metadata
            for(uint32_t i = 0; i < members; i++){
                //use name buffer to avoid null termination issues
                char name_buffer[TARASAUR_MAX_NAME_LEN *2] = {'\0'};
                //read directory to buffer
                if(read(fd_archive, &drty_buf, sizeof(drty_buf)) != sizeof(drty_buf)){ //copy name into separate buffer to deal with null termination
                    perror("Failed to read directory");
                    exit(TARASAUR_ERR_READ);
                }

                memset(name_buffer, 0, sizeof(name_buffer));
                //copy name to name buffer
                strncpy(name_buffer, drty_buf.name, TARASAUR_MAX_NAME_LEN);



                fprintf(stdout, "\tfile name: %s\n", name_buffer); //print filenames
                if(action == ACTION_TOC_LONG){
                    //time vars
                    struct tm* tm;
                    char mtime_buf[64];
                    char atime_buf[64];
                    //generate mode string
                    mode_str[0] = '-';
                    mode_str[1] = (drty_buf.mode & S_IRUSR) ? 'r' : '-';
                    mode_str[2] = (drty_buf.mode & S_IWUSR) ? 'w' : '-';
                    mode_str[3] = (drty_buf.mode & S_IXUSR) ? 'x' : '-';
                    mode_str[4] = (drty_buf.mode & S_IRGRP) ? 'r' : '-';
                    mode_str[5] = (drty_buf.mode & S_IWGRP) ? 'w' : '-';
                    mode_str[6] = (drty_buf.mode & S_IXGRP) ? 'x' : '-';
                    mode_str[7] = (drty_buf.mode & S_IROTH) ? 'r' : '-';
                    mode_str[8] = (drty_buf.mode & S_IWOTH) ? 'w' : '-';
                    mode_str[9] = (drty_buf.mode & S_IXOTH) ? 'x' : '-';
                    mode_str[10] = '\0';

                    //get uid and gid
                    pw = getpwuid(drty_buf.uid);
                    gr = getgrgid(drty_buf.gid);

                    //get and format time strings
                    //mtime
                    tm = localtime(&drty_buf.mtime.tv_sec);
                    if(tm == NULL){
                        fprintf(stderr, "Failed getting mtime");
                        exit(TARASAUR_ERR_TOC);
                    }

                    strftime(mtime_buf, sizeof(mtime_buf), "%Y-%m-%d %H:%M:%S %Z", tm);

                    //atime
                    tm = localtime(&drty_buf.atime.tv_sec);
                    if(tm == NULL){
                        fprintf(stderr, "Failed getting atime");
                        exit(TARASAUR_ERR_TOC);
                    }

                    strftime(atime_buf, sizeof(atime_buf), "%Y-%m-%d %H:%M:%S %Z", tm);

                    //print long TOC
                    printf("\t\t%-16s%s\n", "mode:", mode_str);
                    printf("\t\t%-16s%s\n", "user:", pw ? pw->pw_name : "UKNOWN");
                    printf("\t\t%-16s%s\n", "group:", gr ? gr->gr_name : "UKNOWN");
                    printf("\t\t%-16s%zu\n", "size:", drty_buf.size);
                    printf("\t\t%-16s%s\n", "mtime:", mtime_buf);
                    printf("\t\t%-16s%s\n", "atime:", atime_buf);
                    printf("\t\t%-16s0x%08x\n", "crc32 header:", drty_buf.crc32_header);
                    printf("\t\t%-16s0x%08x\n", "crc32 data:", drty_buf.crc32_data);
                }
            }
            
        }
        /*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
          -                               END TOC                                   -
          =-=-=-=-=-=-=-=-=-=-=-=-=-=-==-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-


          =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
          -                               VALIDATE                                  -
          =-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-*/

          
        if(action == ACTION_VALIDATE){
            uint32_t stored_crc_h = 0;
            uint32_t stored_crc_d = 0;
            unsigned long data_sum = 0;
            unsigned long header_sum = 0;
            uint8_t *crc_data_buf = NULL;
            char name_buf[TARASAUR_MAX_NAME_LEN * 2] = {'\0'};
            off_t meta_off = 0;
            off_t archive_size = 0;

            archive_size = lseek(fd_archive, 0, SEEK_END);
            if(archive_size == -1){
                fprintf(stderr, "lseek failure getting archive size\n");
                exit(EXIT_FAILURE);
            }

            printf("Validating archive file: \"%s\"\n", archive_name);
            //compute crc32 values
            for(uint32_t i = 0; i < members; i++){ 
                //read member size
                meta_off = archive_size - (members * sizeof(tarasaur_directory_t));
                lseek(fd_archive, meta_off + (i * sizeof(tarasaur_directory_t)), SEEK_SET);
                
                //read directory buffer
                if(read(fd_archive, &drty_buf, sizeof(drty_buf)) != sizeof(drty_buf)){ 
                    fprintf(stderr, "Failed to read directory for file: %d\n", i);
                    free(crc_data_buf);
                    exit(TARASAUR_ERR_READ);
                }

                
                //exit if offset is wrong
                if(lseek(fd_archive, drty_buf.data_offset, SEEK_SET) == -1){
                    fprintf(stderr, "error parsing file data\n");
                    exit(EXIT_FAILURE);
                }


                //read member data into buffer
                crc_data_buf = malloc(drty_buf.size);
                if(!crc_data_buf){
                    fprintf(stderr, "Failed to allocate data:\n");
                    free(crc_data_buf);
                    exit(TARASAUR_ERR_READ);
                }
                if(read(fd_archive, crc_data_buf, drty_buf.size) != (ssize_t)drty_buf.size){
                    fprintf(stderr, "Failed to read member size of file: %d\n", i);
                    free(crc_data_buf);
                    exit(TARASAUR_ERR_READ);
                }


                //store crc32 header and data
                stored_crc_h = drty_buf.crc32_header;
                stored_crc_d = drty_buf.crc32_data;
                //set crc values in directories to 0
                drty_buf.crc32_header = 0;
                drty_buf.crc32_data = 0;

                //calculate crc32_header
                header_sum = crc32(0L, (const Bytef *)&drty_buf, sizeof(drty_buf));
                data_sum = crc32(0L, crc_data_buf, drty_buf.size);

                //restore headers to original values
                drty_buf.crc32_header = stored_crc_h;
                drty_buf.crc32_data = stored_crc_d;

                
                strncpy(name_buf, drty_buf.name, TARASAUR_MAX_NAME_LEN); //copy file name

                //print validation results
                printf("Archive member: %s\n", name_buf);
                printf("\t\theader: file 0x%08x        calculated 0x%08lx  %s\n",
                        stored_crc_h, header_sum, (stored_crc_h == header_sum) ? "***   valid ***" : "*** invalid ***");
                printf("\t\tdata: file 0x%08x        calculated 0x%08lx  %s\n",
                        stored_crc_d, data_sum, (stored_crc_d == data_sum) ? "***   valid ***" : "*** invalid ***");

                free(crc_data_buf);
                
            }
            /*=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
            -                               END VALIDATE                                -
            =-=-=-=-=-=-=-=-=-=-=-=-=-=-==-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-*/

        }
        
    }

    exit(EXIT_SUCCESS);
}
