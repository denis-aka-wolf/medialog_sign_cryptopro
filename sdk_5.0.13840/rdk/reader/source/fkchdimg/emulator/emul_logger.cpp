#include "reader/dprint2.h"
#include "reader/dbtrace_initer.h"
#include "compiler_attributes.h"

#ifndef NO_DB_TRACE
DLL_LOCAL TSupportDbContext* db_ctx = NULL;
static DbTraceInitializer log_initer(_TEXT("fkcemul"), db_ctx);
#endif /*NO_DB_TRACE*/
