use std::io;

#[cfg(target_arch = "x86_64")]
const AUDIT_ARCH: u32 = 0xc000_003e;
#[cfg(target_arch = "aarch64")]
const AUDIT_ARCH: u32 = 0xc000_00b7;

#[cfg(any(target_arch = "x86_64", target_arch = "aarch64"))]
pub(super) fn restrict() -> io::Result<()> {
    const LOAD_WORD_ABSOLUTE: u16 = 0x20;
    const JUMP_IF_EQUAL: u16 = 0x15;
    const RETURN: u16 = 0x06;
    const ARCH_OFFSET: u32 = 4;
    const NUMBER_OFFSET: u32 = 0;

    // This precedes request parsing and any interaction with the JS engine.
    // SAFETY: close_range receives three integer arguments and retains stdio.
    if unsafe { libc::syscall(libc::SYS_close_range, 3u32, u32::MAX, 0u32) } != 0 {
        return Err(io::Error::last_os_error());
    }

    let rule = |code, jt, jf, k| libc::sock_filter { code, jt, jf, k };
    let mut filter = vec![
        rule(LOAD_WORD_ABSOLUTE, 0, 0, ARCH_OFFSET),
        rule(JUMP_IF_EQUAL, 1, 0, AUDIT_ARCH),
        rule(RETURN, 0, 0, libc::SECCOMP_RET_KILL_PROCESS),
        rule(LOAD_WORD_ABSOLUTE, 0, 0, NUMBER_OFFSET),
    ];
    for syscall in [
        libc::SYS_read,
        libc::SYS_write,
        libc::SYS_readv,
        libc::SYS_writev,
        libc::SYS_close,
        libc::SYS_fstat,
        libc::SYS_brk,
        libc::SYS_mmap,
        libc::SYS_munmap,
        libc::SYS_mprotect,
        libc::SYS_mremap,
        libc::SYS_madvise,
        libc::SYS_clock_gettime,
        libc::SYS_gettimeofday,
        libc::SYS_futex,
        libc::SYS_getrandom,
        libc::SYS_getpid,
        libc::SYS_gettid,
        libc::SYS_rt_sigprocmask,
        libc::SYS_rt_sigreturn,
        libc::SYS_sigaltstack,
        libc::SYS_exit,
        libc::SYS_exit_group,
    ] {
        filter.push(rule(JUMP_IF_EQUAL, 0, 1, syscall as u32));
        filter.push(rule(RETURN, 0, 0, libc::SECCOMP_RET_ALLOW));
    }
    filter.push(rule(
        RETURN,
        0,
        0,
        libc::SECCOMP_RET_ERRNO | libc::EPERM as u32,
    ));
    let program = libc::sock_fprog {
        len: filter.len() as u16,
        filter: filter.as_mut_ptr(),
    };
    // SAFETY: The first prctl takes only integer arguments. The kernel copies
    // the filter synchronously from a live program whose backing Vec is stable.
    let result = unsafe {
        if libc::prctl(libc::PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0 {
            return Err(io::Error::last_os_error());
        }
        libc::syscall(
            libc::SYS_seccomp,
            libc::SECCOMP_SET_MODE_FILTER,
            libc::SECCOMP_FILTER_FLAG_TSYNC,
            &program,
        )
    };
    if result == 0 {
        Ok(())
    } else {
        Err(io::Error::last_os_error())
    }
}

#[cfg(not(any(target_arch = "x86_64", target_arch = "aarch64")))]
pub(super) fn restrict() -> io::Result<()> {
    Err(io::Error::new(
        io::ErrorKind::Unsupported,
        "unsupported sandbox architecture",
    ))
}

pub(super) fn verify_io_denied() -> io::Result<()> {
    // SAFETY: Both syscalls use constant valid arguments. A successful call is
    // unexpected and its descriptor is closed before reporting setup failure.
    unsafe {
        let file = libc::open(c"/dev/null".as_ptr(), libc::O_RDONLY | libc::O_CLOEXEC);
        if file >= 0 {
            libc::close(file);
            return Err(io::Error::other("filesystem access was not blocked"));
        }
        if io::Error::last_os_error().raw_os_error() != Some(libc::EPERM) {
            return Err(io::Error::other("unexpected filesystem probe result"));
        }
        let socket = libc::socket(libc::AF_INET, libc::SOCK_STREAM, 0);
        if socket >= 0 {
            libc::close(socket);
            return Err(io::Error::other("network access was not blocked"));
        }
        if io::Error::last_os_error().raw_os_error() != Some(libc::EPERM) {
            return Err(io::Error::other("unexpected network probe result"));
        }
    }
    Ok(())
}
