/*
 * getentropy() by wrapping getrandom(), for µClibc-ng
 *
 * © 2025 mirabilos Ⓕ CC0 or MirBSD or GNU LGPLv2
 *
 * Note: may be a thread cancellation point, unlike the
 * implementations in glibc and musl libc. Should this
 * ever become a concern, it will need patching.
 */

#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/syscall.h>

/*
 * Linux before 3.17 has no getrandom(). The function is always declared,
 * so use /dev/urandom there. Fails with ENOSYS if that isn't usable, so
 * that callers can tell it from a real error.
 */
static int
getentropy_urandom(unsigned char *buf, size_t len)
{
	struct stat st;
	ssize_t n;
	int fd;

	do {
		fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC | O_NOCTTY);
	} while (fd == -1 && errno == EINTR);
	if (fd == -1) {
		errno = ENOSYS;
		return (-1);
	}
	/* don't trust a regular file somebody put there */
	if (fstat(fd, &st) == -1 || !S_ISCHR(st.st_mode)) {
		close(fd);
		errno = ENOSYS;
		return (-1);
	}

	while (len > 0) {
		n = read(fd, buf, len);
		if (n == -1 && errno == EINTR)
			continue;
		if (n <= 0) {
			close(fd);
			errno = EIO;
			return (-1);
		}
		buf += n;
		len -= (size_t)n;
	}
	close(fd);
	return (0);
}

int
getentropy(void *__buf, size_t __len)
{
#ifdef __NR_getrandom
	ssize_t n;
#endif

	if (__len > 256U) {
		errno = EIO;
		return (-1);
	}

#ifdef __NR_getrandom
 again:
	if ((n = getrandom(__buf, __len, 0)) == -1)
		switch (errno) {
		case EAGAIN: /* should not happen but better safe than sorry */
		case EINTR:
			goto again;
		case ENOSYS:
			/* kernel older than the headers */
			return (getentropy_urandom(__buf, __len));
		default:
			errno = EIO;
			/* FALLTHROUGH */
		case EFAULT:
			return (-1);
		}
	if ((size_t)n != __len)
		/* also shouldn’t happen (safety net) */
		goto again;
	return (0);
#else
	return (getentropy_urandom(__buf, __len));
#endif
}
