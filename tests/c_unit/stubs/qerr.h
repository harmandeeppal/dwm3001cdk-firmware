#ifndef COMP971_HOST_STUB_QERR_H
#define COMP971_HOST_STUB_QERR_H

/* Minimal host-test stub for Qorvo SDK qerr.h so pure safety modules compile under gcc. */
enum qerr
{
    QERR_SUCCESS = 0,
    QERR_EINVAL = -22,
};

#endif /* COMP971_HOST_STUB_QERR_H */
