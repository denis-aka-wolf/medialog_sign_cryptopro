#if !defined _VISIBILITY_H_
#define _VISIBILITY_H_

#if defined(UNIX) && defined(__GNUC__) && __GNUC__ >= 4
// Для динамических библиотек на Unix задаём видимость символов при наличии поддержки.
#define CPRO_PUBLIC_API __attribute__((visibility("default")))
#else
// Для Windows сейчас не используем. Весь API определяется в DEF файлах, состав библиотек местами отличается ощутимо.
// Для сборки статических библиотек задавать default видимость вредно.
// Если компилятор на Unix не поддерживает атрибуты видимости, то ничего сделать не можем.
#define CPRO_PUBLIC_API
#endif

#endif // !_VISIBILITY_H_
