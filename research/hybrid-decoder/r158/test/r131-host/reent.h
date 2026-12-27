#ifndef MOCK_REENT_H
#define MOCK_REENT_H
struct _reent {int _errno;};
#define _REENT_ERRNO(r) ((r)->_errno)
#endif
