#include "reader/dbtrace_initer.h"

TSupportDbContext* db_ctx = NULL;
static DbTraceInitializer log_initer(_TEXT("fkcemul"), db_ctx);
