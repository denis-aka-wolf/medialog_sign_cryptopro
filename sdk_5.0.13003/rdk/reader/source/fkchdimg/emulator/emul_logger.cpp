#include "reader/dbtrace_initer.h"
#include "compiler_attributes.h"

DLL_LOCAL TSupportDbContext* db_ctx = NULL;
static DbTraceInitializer log_initer(_TEXT("fkcemul"), db_ctx);
