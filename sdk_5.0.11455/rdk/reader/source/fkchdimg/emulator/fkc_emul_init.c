#include "fkc_emul.h"
#include "apdu_handle_common.h"
#include "file_system_opers.h"

const BYTE ATR[] = { 0x3B, 0x6F, 0x00, 0xFF, 0x00, 0x63, 0x70, 0x65, 0x6d, 0x75, 0x6c, 0x66, 0x6b, 0x63, 0x20, 0x00, 0x00, 0x90, 0x00 };
const DWORD ATR_SIZE = sizeof(ATR);

DWORD reset_card(TEmulContext ** ctx) {
    TEmulContext * tmp_ctx;
    DWORD err;

    destroy_context(*ctx);

    err = create_context(&tmp_ctx);
    if (err)
	return err;
    *ctx = tmp_ctx;
    return 0;
}

DWORD create_context(TEmulContext ** context) {
    TEmulContext * ctx;
    ctx = malloc(sizeof(TEmulContext));
    if (ctx == NULL) {
	support_unload_library();
	return (DWORD)NTE_NO_MEMORY;
    }
    memset(ctx, 0, sizeof(TEmulContext));

#ifndef UNIX
    ctx->handle = INVALID_HANDLE_VALUE;
#endif /* UNIX */
    *context = ctx;
    return 0;
}

void destroy_context(TEmulContext * ctx) {
    /* Провека входных параметров. */
    if (ctx == NULL)
	return;

    if (ctx->enum_info) {
	support_closedir(ctx->enum_info);
	ctx->enum_info = NULL;
    }

    if (ctx->file_name) {
	close_file(ctx);
    }
    if (ctx->folder)
	folder_close(NULL, ctx);

    if (ctx->common_context) {
	DestroyCommonContext(ctx->common_context);
	ctx->common_context = NULL;
	ctx->selected = FALSE;
    }

    if (ctx->hash_ctx.len) {
	destroy_hash_queue_ctx(ctx->hash_ctx);
    }

    free(ctx);
    support_unload_library();
}
