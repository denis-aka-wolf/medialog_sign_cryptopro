#ifndef STRNLEN_DEF_H
#define STRNLEN_DEF_H
    #if !defined _WIN32 && defined HAVE_CPRO_CONFIG_H && !defined HAVE_STRNLEN
	static SUP_INLINE size_t
	strnlen(const char *s, size_t maxlen)
	{
	    size_t i;

	    for(i = 0; i < maxlen && s[i]; i++)
		;
	    return i;
	}
    #endif /* !_WIN32 && HAVE_CPRO_CONFIG_H && !HAVE_STRNLEN */
    #if !defined _WIN32 && defined HAVE_CPRO_CONFIG_H && !defined HAVE_WCSNLEN
	static SUP_INLINE size_t
	wcsnlen(const wchar_t *ws, size_t maxlen)
	{
	    size_t i;

	    for(i = 0; i < maxlen && ws[i]; i++)
		;
	    return i;
	}
    #elif defined(SOLARIS) && defined(__cplusplus) &&  __cplusplus >= 201103L && PROCESSOR_TYPE == PROC_TYPE_SPARC /* _WIN32 && HAVE_CPRO_CONFIG_H && !HAVE_WCSNLEN */
	using std::wcsnlen;
    #endif /* defined(SOLARIS) && defined(__cplusplus) &&  __cplusplus >= 201103L */
#endif //STRNLEN_DEF_H
