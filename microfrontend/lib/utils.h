#ifndef MICROFRONTEND_LIB_UTILS_H_
#define MICROFRONTEND_LIB_UTILS_H_

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#if defined(__ICCARM__) || defined(__IAR_SYSTEMS_ICC__)

#include <yfuns.h>

#ifndef stderr
#define stderr ((void *)0)
#endif

static inline int sl_microfrontend_fprintf(void *stream, const char *format, ...)
{
  char message[128];
  va_list args;
  int length;
  size_t nbytes;

  (void)stream;

  va_start(args, format);
  length = vsnprintf(message, sizeof(message), format, args);
  va_end(args);

  if (length <= 0) {
    return length;
  }

  nbytes = (size_t)length;
  if (nbytes >= sizeof(message)) {
    nbytes = sizeof(message) - 1U;
  }

  (void)__write(_LLIO_STDERR, (const unsigned char *)message, nbytes);
  return (int)nbytes;
}

#undef fprintf
#define fprintf(stream, fmt, ...) \
  sl_microfrontend_fprintf((stream), (fmt), ##__VA_ARGS__)

#elif defined(__clang__)

#ifndef stderr
#define stderr ((void *)0)
#endif

#undef fprintf
#define fprintf(stream, fmt, ...) \
  ((void)(stream), printf((fmt), ##__VA_ARGS__))

#elif defined(__GNUC__)

/* GCC/newlib: upstream `fprintf(stderr, ...)` is supported. */

#endif

#endif  // MICROFRONTEND_LIB_UTILS_H_
