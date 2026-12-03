#include "fkc_emul.h"
#include "Service.H"

const TCHAR * READER_NAME = _TEXT("Bix VIRTUAL_CARD_READER 0");
const TCHAR * PIPE_PREFIX = _TEXT("\\\\.\\pipe\\");
TCHAR * global_emulator_path = NULL;
HANDLE  hServerStopEvent = NULL;
BOOL connected = TRUE;


static DWORD read_from_pipe(HANDLE pipe, BYTE * buffer, DWORD buffer_length) {
    BOOL success;
    DWORD err;
    DWORD real_read = 0;
    do {
	success = ReadFile(pipe, buffer, buffer_length, &real_read, NULL);
	if (!success) {
	    err = GetLastError();
	    if (err != ERROR_MORE_DATA)
		return err;
	}
    } while (!success);
    return 0;
}

static DWORD write_to_pipe(HANDLE pipe, BYTE * buffer, DWORD buffer_length) {
    BOOL success;
    DWORD written = 0;
    success = WriteFile(pipe, buffer, buffer_length, &written, NULL);
    if (!success)
	return GetLastError();
    FlushFileBuffers(pipe);
    return 0;
}

void __cdecl handle_pipe(void * args) {
    DWORD err;
    TEmulContext * ctx;
    HANDLE pipe = (HANDLE)args;
    err = create_context(&ctx);
    if (err)
	_endthreadex(err);
    
    while (!err) {
	DWORD command = 0;
	BYTE apdu[BUFSIZE] = { 0 };
	BYTE resp[BUFSIZE] = { 0 };
	DWORD resp_len = MAX_APDU_LEN;
	DWORD apdu_len = 0;
	DWORD atr_len;
	err = read_from_pipe(pipe, (BYTE*)&command, sizeof(command));
	if (err)
	    break;

	switch (command) {
	    case 0:
		reset_card(&ctx); //-V796
	    case 1:
		if (connected) {
		    atr_len = ATR_SIZE;
		    err = write_to_pipe(pipe, (BYTE*)&atr_len, sizeof(DWORD));
		    if (err)
			break;

		    err = write_to_pipe(pipe, (BYTE*)ATR, atr_len);
		    if (err)
			break;
		}
		else {
		    DWORD no_card = 0;
		    err = write_to_pipe(pipe, (BYTE*)&no_card, sizeof(DWORD));
		    if (err)
			break;
		}
		break;
	    case 2:
		err = read_from_pipe(pipe, (BYTE*)&apdu_len, sizeof(apdu_len));
		if (err)
		    break;
		err = read_from_pipe(pipe, apdu, apdu_len);
		if (err)
		    break;

		process_apdu(ctx, apdu, apdu_len, resp, &resp_len);

		err = write_to_pipe(pipe, (BYTE*)&resp_len, sizeof(DWORD));
		if (err)
		    break;
		err = write_to_pipe(pipe, resp, resp_len);
		if (err)
		    break;
		break;
	}
    }
    if (err) 
	_endthreadex(err);
    destroy_context(ctx);
}

static DWORD ConnectToPipe(TCHAR * pipe_name, HANDLE * pipe_out) {
    DWORD err;
    HANDLE pipe;
    for (;;) {
	pipe = CreateFile(pipe_name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (pipe != INVALID_HANDLE_VALUE)
	    break;
	err = GetLastError();
	if (err != ERROR_PIPE_BUSY)
	    return err;
	if (!WaitNamedPipe(pipe_name, 5000))
	    return (DWORD)ERROR_PIPE_BUSY;
    }
    *pipe_out = pipe;
    return 0;
}

VOID ServiceStart(DWORD dwArgc, LPTSTR *lpszArgv) {
    SCARDCONTEXT sc = 0;
    SCARDHANDLE sh = 0;
    DWORD err;
    DWORD protocol;
    BYTE data[256];
    DWORD data_len = 256;
    BYTE readerType;
    TCHAR pipe_name[256];
    TCHAR event_pipe_name[256];
    int port;
    int event_port;
    HANDLE event_pipe = 0;
    HANDLE pipe = 0;
    HANDLE pipe_thread = 0;
    DWORD command = 1;

    err = support_load_library();
    if (err)
	goto done;
    if (support_path2dir(NULL, NULL, NULL)) {
	err = (DWORD)NTE_PROVIDER_DLL_FAIL;
	goto done;
    }

    if (dwArgc > 2 && *lpszArgv[2] != _TEXT('\0') ) {
	global_emulator_path = support_tcsdup(lpszArgv[2]);
        if (!global_emulator_path) {
            err = (DWORD)NTE_NO_MEMORY;
            goto done;
        }    
    }
    
    hServerStopEvent = CreateEvent(
	NULL,    // no security attributes
	TRUE,    // manual reset event
	FALSE,   // not-signalled
	NULL);   // no name
    if (!hServerStopEvent)
	goto done;

    err = SCardEstablishContext(SCARD_SCOPE_USER, NULL, NULL, &sc);
    if (err)
	goto done;
    err = SCardConnect(sc, READER_NAME, SCARD_SHARE_DIRECT, SCARD_PROTOCOL_UNDEFINED, &sh, &protocol);
    if (err)
	goto done;
    err = SCardGetAttrib(sh, 0x7a009, data, &data_len);
    if (err)
	goto done;
    readerType = data[0];
    if (readerType == MODE_PIPE) {
	data_len = 256;
	err = SCardGetAttrib(sh, 0x7a00a, data, &data_len);
	if (err)
	    goto done;
	_tcscpy(pipe_name, PIPE_PREFIX);
	_ascii2cpy(pipe_name + _tcslen(pipe_name), (char*)data); //-V810

	data_len = 256;
	err = SCardGetAttrib(sh, 0x7a00b, data, &data_len);
	if (err)
	    goto done;
	_tcscpy(event_pipe_name, PIPE_PREFIX);
	_ascii2cpy(event_pipe_name + _tcslen(event_pipe_name), (char*)data); //-V810
    }
    else if (readerType == MODE_TCP) {
	data_len = 256;
	err = SCardGetAttrib(sh, 0x7a00a, data, &data_len);
	if (err)
	    goto done;
	port = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);

	data_len = 256;
	err = SCardGetAttrib(sh, 0x7a00b, data, &data_len);
	if (err)
	    goto done;
	event_port = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    }
    SCardDisconnect(sh, SCARD_RESET_CARD);
    sh = 0;
    SCardReleaseContext(sc);
    sc = 0;

    if (readerType == MODE_PIPE) {
	err = ConnectToPipe(pipe_name, &pipe);
	if (err)
	    goto done;
	err = ConnectToPipe(event_pipe_name, &event_pipe);
	if (err)
	    goto done;

	pipe_thread = (HANDLE)_beginthread(&handle_pipe, 0, (void*)pipe);
	if (!pipe_thread) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}

	err = write_to_pipe(event_pipe, (BYTE*)&command, sizeof(DWORD));
	if (err)
	    goto done;

	ReportStatusToSCMgr(SERVICE_RUNNING, 0, 0);

	WaitForSingleObject(hServerStopEvent, INFINITE);

	command = 0;
	connected = FALSE;
	err = write_to_pipe(event_pipe, (BYTE*)&command, sizeof(DWORD));
	if (err)
	    goto done;
    }
    else {
	err = (DWORD)ERROR_IMPLEMENTATION_LIMIT;
    }
done:
    if (pipe_thread) TerminateThread(pipe_thread, 0);
    if (pipe) CloseHandle(pipe);
    if (event_pipe) CloseHandle(event_pipe);
    if (sh) SCardDisconnect(sh, SCARD_RESET_CARD);
    if (sc) SCardReleaseContext(sc);
    return;
}

VOID ServiceStop() {
    if (hServerStopEvent)
	SetEvent(hServerStopEvent);
    free(global_emulator_path);
    global_emulator_path = NULL;
}
