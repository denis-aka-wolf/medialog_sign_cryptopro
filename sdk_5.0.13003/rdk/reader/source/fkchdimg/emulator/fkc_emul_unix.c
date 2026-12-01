//daemon sample from: http://stackoverflow.com/questions/17954432/creating-a-daemon-in-linux

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "fkc_emul.h"

#define DEFAULT_PORT "35963"
#include <sys/socket.h>
#include <netdb.h>
#   define INVALID_SOCKET (-1)
#   define IS_SOCKET_ERROR(a) (a<0)
typedef int SOCKET;
typedef struct sockaddr_in SOCKADDR_IN;
typedef struct sockaddr *LPSOCKADDR;

#if !defined (closesocket)
#define closesocket close
#endif //!defined (closesocket)

TCHAR * global_emulator_path = NULL;

static void daemon_start()
{
    pid_t pid;
    int x;

    /* Fork off the parent process */
    pid = fork();

    /* An error occurred */
    if (pid < 0)
        exit(EXIT_FAILURE);

    /* Success: Let the parent terminate */
    if (pid > 0)
        exit(EXIT_SUCCESS);

    /* On success: The child process becomes session leader */
    if (setsid() < 0)
        exit(EXIT_FAILURE);

    /* Catch, ignore and handle signals */
    //TODO: Implement a working signal handler */
    signal(SIGCHLD, SIG_IGN);
    signal(SIGHUP, SIG_IGN);

    /* Fork off for the second time*/
    pid = fork();

    /* An error occurred */
    if (pid < 0)
        exit(EXIT_FAILURE);

    /* Success: Let the parent terminate */
    if (pid > 0)
        exit(EXIT_SUCCESS);

    /* Set new file permissions */
    umask(0);

    /* Change the working directory to the root directory */
    /* or another appropriated directory */
    int res = chdir("/");
    UNUSED(res);
    /* XXX check the return value */

    /* Close all open file descriptors */
    for (x = 2; x>0; x--)
        close (x);
}

SUP_INLINE
static int WSAGetLastError()
{
    return errno;
}


static int InitConnection(SOCKET *channel) {

    struct addrinfo *result = NULL;
    struct addrinfo *ptr = NULL;
    struct addrinfo hinst;
    int err;
    SOCKET ConnectSocket = INVALID_SOCKET;

    memset(&hinst, 0, sizeof(hinst));

    hinst.ai_family = AF_INET;
    hinst.ai_socktype = SOCK_STREAM;
    hinst.ai_protocol = 0;
    hinst.ai_flags = 0;

    err = getaddrinfo("localhost", DEFAULT_PORT, &hinst, &result);
    if (err != 0) {
        return err;
    }

    ptr = result;

    ConnectSocket = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
    if (ConnectSocket == INVALID_SOCKET) {
        err = WSAGetLastError();
        freeaddrinfo(result);
        return (DWORD)NTE_FAIL;
    }

    err = connect(ConnectSocket, ptr->ai_addr, (int)ptr->ai_addrlen);
    if (IS_SOCKET_ERROR(err)) {
        closesocket(ConnectSocket);
        ConnectSocket = INVALID_SOCKET;
        freeaddrinfo(result);
        return err;
    }

    freeaddrinfo(result);

    // проверка неудачного подключения
    if (ConnectSocket == INVALID_SOCKET) {
        return 1;
    }

    *channel = ConnectSocket;

    return 0;
}

static void CloseConnection(SOCKET channel) {
    close(channel);
}

static DWORD write_to_reader(SOCKET channel, BYTE * buffer, DWORD buffer_length) {
    int ret;
    ret = send(channel, (char*)buffer, buffer_length, 0);
    if (IS_SOCKET_ERROR(ret)) {
        DWORD err = WSAGetLastError();
        return err ? err : (DWORD)NTE_FAIL;
    }
    return 0;
}

static DWORD read_from_reader(SOCKET channel, BYTE * buffer, DWORD buffer_length) {
    int ret;
    ret = recv(channel, (char*)buffer, buffer_length, 0);
    if (ret <= 0) {
        DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkcemul stops. error received %d bytes, waited for %d bytes"), ret, buffer_length));
        DWORD err = WSAGetLastError();
        return err ? err : (DWORD)NTE_FAIL;
    }
    return 0;
}

static WORD swap_len(WORD length) {
    return ((length >> 8) & 0xFF) | ((length << 8) & 0xFF00);
}

int main(int argc, char ** argv) {
    DWORD err;
    SOCKET channel = 0;
    TEmulContext * ctx = NULL;
    if (argc == 1) {
        daemon_start();
    }
    else {
        if (strcmp(argv[1], "--debug") != 0) {
            printf ("Usage: fkcemul [--debug] [path2config]\n");
            return -1;
        }
        if (argc > 2 && *argv[2] != '\0') {
            global_emulator_path = strdup (argv[2]);
            if (!global_emulator_path)
                return -1;
        }
    }
    err = (DWORD)InitConnection(&channel);
    if (err)
        return err;

    err = create_context(&ctx);
    if (err)
        goto done;

    for (;;) {
        WORD length = 0;
        BYTE apdu[BUFSIZE] = { 0 };
        BYTE resp[BUFSIZE] = { 0 };
        DWORD resp_len = MAX_APDU_LEN;
        err = read_from_reader(channel, (BYTE*)&length, sizeof(length));
        if (err)
            goto done;

	// длина в big-endian передавалась
        length = swap_len(length);

        if (length == 0)
            continue;

        if (length == 1) {
            BYTE command;

            err = read_from_reader(channel, (BYTE*)&command, sizeof(command));
            if (err)
                goto done;
            switch (command) {
                // Power off
                case 0:
                    // Power on
                case 1:
                    // Reset
                case 2:
                    err = reset_card(&ctx);
       	 	    if (err)
                	goto done;
		    continue;
                case 4: {
                    WORD atr_len = swap_len((WORD)(ATR_SIZE & 0xFFFF));
                    err = write_to_reader(channel, (BYTE*)&atr_len, sizeof(WORD));
                    if (err)
                        goto done;
                    err = write_to_reader(channel, (BYTE*)ATR, ATR_SIZE);
                    if (err)
                        goto done;
                    continue;
                }
                default: {
                    err = (DWORD)ERROR_NOT_SUPPORTED;
                    goto done;
                }
            }
        }

	// если длина больше 1, значит APDU
        err = read_from_reader(channel, apdu, length);
        if (err)
            goto done;

        process_apdu(ctx, apdu, length, resp, &resp_len);

        length = swap_len((WORD)(resp_len & 0xFFFF));
        err = write_to_reader(channel, (BYTE*)&length, sizeof(length));
        if (err)
            goto done;

        err = write_to_reader(channel, resp, resp_len);
        if (err)
            goto done;
    }

done:
    destroy_context(ctx);
    CloseConnection(channel);
    free (global_emulator_path);
    global_emulator_path = NULL;
    return err;
}
