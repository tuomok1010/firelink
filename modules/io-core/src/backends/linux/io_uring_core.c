#if defined(__linux__)
#include "io_uring_core.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdatomic.h>
#include <linux/io_uring.h>

/*
These are the public API functions for the vtable
 */
static fl_io_error_t io_uring_init(fl_io_context_t* ctx);
static fl_io_error_t io_uring_submit(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t
io_uring_poll(fl_io_context_t* ctx,
              fl_io_completion_t* completions, size_t capacity,
              int timeout_ms, int* n_completions);
static fl_io_error_t io_uring_cancel(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t io_uring_destroy(fl_io_context_t* ctx);

static fl_io_error_t io_uring_associate(fl_io_context_t* ctx,
                                        void* handle);

/*
Internal io functions
*/
static fl_io_error_t io_uring_read_file(fl_io_context_t* ctx,
                                        fl_io_operation_t* op);
static fl_io_error_t io_uring_write_file(fl_io_context_t* ctx,
                                         fl_io_operation_t* op);
static fl_io_error_t io_uring_accept(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t io_uring_connect(fl_io_context_t* ctx,
                                      fl_io_operation_t* op);
static fl_io_error_t io_uring_send(fl_io_context_t* ctx,
                                   fl_io_operation_t* op);
static fl_io_error_t io_uring_send_to(fl_io_context_t* ctx,
                                      fl_io_operation_t* op);
static fl_io_error_t io_uring_recv(fl_io_context_t* ctx,
                                   fl_io_operation_t* op);
static fl_io_error_t io_uring_recv_from(fl_io_context_t* ctx,
                                        fl_io_operation_t* op);
static fl_io_error_t io_uring_disconnect(fl_io_context_t* ctx,
                                         fl_io_operation_t* op);
static fl_io_error_t io_uring_timeout(fl_io_context_t* ctx,
                                      fl_io_operation_t* op);

/*io_uring*/
#define QUEUE_DEPTH 64
#define BLOCK_SZ 1024

/* Macros for barriers needed by io_uring */
#define io_uring_smp_store_release(p, v)                       \
  atomic_store_explicit((_Atomic __typeof__(*(p))*)(p), (v),   \
                        memory_order_release)
#define io_uring_smp_load_acquire(p)                           \
  atomic_load_explicit((_Atomic __typeof__(*(p))*)(p),         \
                       memory_order_acquire)

static int io_uring_setup(unsigned entries,
                          struct io_uring_params* p);

static int io_uring_enter(int ring_fd, unsigned int to_submit,
                          unsigned int min_complete,
                          unsigned int flags);

typedef struct
{
  unsigned* head;
  unsigned* tail;
  unsigned* ring_mask;
  unsigned* ring_entries;
  unsigned* flags;
  unsigned* array;
  struct io_uring_sqe* sqes;
} io_uring_sq_ring_t;

typedef struct
{
  unsigned* head;
  unsigned* tail;
  unsigned* ring_mask;
  unsigned* ring_entries;
  struct io_uring_cqe* cqes;
} io_uring_cq_ring_t;

typedef struct
{
  int io_uring_fd;
  io_uring_sq_ring_t sq_ring;
  io_uring_cq_ring_t cq_ring;

  void* sq_ring_ptr;
  void* cq_ring_ptr;

  size_t sq_ring_size;
  size_t cq_ring_size;

  size_t sqes_size;

} io_uring_backend_data_t;

typedef struct
{
  fl_io_operation_t* op;
} io_uring_op_user_data_t;

static const struct fl_io_backend_vtable io_uring_vtable = {
  .init = io_uring_init,
  .submit = io_uring_submit,
  .poll = io_uring_poll,
  .cancel = io_uring_cancel,
  .destroy = io_uring_destroy,
  .associate = io_uring_associate};

static fl_io_error_t io_uring_init(fl_io_context_t* ctx)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)calloc(1, sizeof(*data));

  if (data == NULL)
    return FL_IO_E_UNKNOWN;

  struct io_uring_params p;
  void* sq_ptr;
  void* cq_ptr;

  memset(&p, 0, sizeof(p));
  data->io_uring_fd = io_uring_setup(QUEUE_DEPTH, &p);
  if (data->io_uring_fd < 0)
  {
    int err = -data->io_uring_fd;
    free(data);
    return map_error(err);
  }

  /*
   * io_uring communication happens via 2 shared kernel-user
   * space ring buffers, which can be jointly mapped with a
   * single mmap() call in kernels >= 5.4.
   */

  int sring_size =
    p.sq_off.array + p.sq_entries * sizeof(unsigned);
  int cring_size =
    p.cq_off.cqes + p.cq_entries * sizeof(struct io_uring_cqe);

  /* Rather than check for kernel version, the recommended way
   * is to check the features field of the io_uring_params
   * structure, which is a bitmask. If IORING_FEAT_SINGLE_MMAP
   * is set, we can do away with the second mmap() call to map
   * in the completion ring separately.
   */
  if (p.features & IORING_FEAT_SINGLE_MMAP)
  {
    if (cring_size > sring_size)
      sring_size = cring_size;
    cring_size = sring_size;
  }

  /* Map in the submission and completion queue ring buffers.
   *  Kernels < 5.4 only map in the submission queue, though.
   */
  sq_ptr = mmap(0, sring_size, PROT_READ | PROT_WRITE,
                MAP_SHARED | MAP_POPULATE, data->io_uring_fd,
                IORING_OFF_SQ_RING);

  if (sq_ptr == MAP_FAILED)
  {
    int err = errno;
    close(data->io_uring_fd);
    free(data);
    return map_error(err);
  }

  if (p.features & IORING_FEAT_SINGLE_MMAP)
  {
    cq_ptr = sq_ptr;
  }
  else
  {
    /* Map in the completion queue ring buffer in older kernels
     * separately */
    cq_ptr = mmap(0, cring_size, PROT_READ | PROT_WRITE,
                  MAP_SHARED | MAP_POPULATE, data->io_uring_fd,
                  IORING_OFF_CQ_RING);

    if (cq_ptr == MAP_FAILED)
    {
      int err = errno;
      munmap(sq_ptr, sring_size);
      close(data->io_uring_fd);
      free(data);
      return map_error(err);
    }
  }

  /* Save useful fields for later easy reference */
  data->sq_ring.tail = sq_ptr + p.sq_off.tail;
  data->sq_ring.ring_mask = sq_ptr + p.sq_off.ring_mask;
  data->sq_ring.array = sq_ptr + p.sq_off.array;
  data->sq_ring.head = sq_ptr + p.sq_off.head;
  data->sq_ring.ring_entries = sq_ptr + p.sq_off.ring_entries;
  data->sq_ring_ptr = sq_ptr;
  data->sq_ring_size = sring_size;
  data->sqes_size = p.sq_entries * sizeof(struct io_uring_sqe);

  /* Map in the submission queue entries array */
  data->sq_ring.sqes =
    mmap(0, p.sq_entries * sizeof(struct io_uring_sqe),
         PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE,
         data->io_uring_fd, IORING_OFF_SQES);

  if (data->sq_ring.sqes == MAP_FAILED)
  {
    int err = errno;
    if (cq_ptr != sq_ptr)
      munmap(cq_ptr, cring_size);

    munmap(sq_ptr, sring_size);
    close(data->io_uring_fd);
    free(data);
    return map_error(err);
  }

  /* Save useful fields for later easy reference */
  data->cq_ring.head = cq_ptr + p.cq_off.head;
  data->cq_ring.tail = cq_ptr + p.cq_off.tail;
  data->cq_ring.ring_mask = cq_ptr + p.cq_off.ring_mask;
  data->cq_ring.cqes = cq_ptr + p.cq_off.cqes;
  data->cq_ring_ptr = cq_ptr;
  data->cq_ring_size = cring_size;

  ctx->backend_data = data;
  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_submit(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  fl_io_error_t res = 0;
  switch (op->type)
  {
    case FL_IO_OP_READ:
      res = io_uring_read_file(ctx, op);
      break;
    case FL_IO_OP_WRITE:
      res = io_uring_write_file(ctx, op);
      break;
    case FL_IO_OP_ACCEPT:
      res = io_uring_accept(ctx, op);
      break;
    case FL_IO_OP_CONNECT:
      res = io_uring_connect(ctx, op);
      break;
    case FL_IO_OP_SEND:
      res = io_uring_send(ctx, op);
      break;
    case FL_IO_OP_SEND_TO:
      res = io_uring_send_to(ctx, op);
      break;
    case FL_IO_OP_RECV:
      res = io_uring_recv(ctx, op);
      break;
    case FL_IO_OP_RECV_FROM:
      res = io_uring_recv_from(ctx, op);
      break;
    case FL_IO_OP_DISCONNECT:
      res = io_uring_disconnect(ctx, op);
      break;
    case FL_IO_OP_TIMEOUT:
      res = io_uring_timeout(ctx, op);
      break;
    default:
      res = FL_IO_E_OPERATION_NOT_SUPPORTED;
      break;
  }

  return res;
}

static fl_io_error_t
io_uring_poll(fl_io_context_t* ctx,
              fl_io_completion_t* completions, size_t capacity,
              int timeout_ms, int* n_completions)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  /* Read barrier */
  unsigned head = io_uring_smp_load_acquire(data->cq_ring.head);

  unsigned int count = 0;
  /* Loop until ring buffer is empty or capacity reached */
  while (head != *data->cq_ring.tail && count < capacity)
  {
    /* Get the entry */
    struct io_uring_cqe* cqe =
      &data->cq_ring.cqes[head & (*data->cq_ring.ring_mask)];

    fl_io_error_t err = FL_IO_E_NONE;
    int bytes_transferred = cqe->res;
    if (cqe->res < 0)
    {
      err = map_error(-cqe->res);
      bytes_transferred = 0;
    }

    io_uring_op_user_data_t* op_data =
      (io_uring_op_user_data_t*)cqe->user_data;
    completions[count].operation = op_data->op;
    completions[count].user_data = op_data->op->user_data;
    completions[count].result = err;
    completions[count].bytes_transferred = bytes_transferred;

    free(op_data);
    ++count;
    ++head;
  }

  /* Write barrier so that update to the head are made visible
   */
  io_uring_smp_store_release(data->cq_ring.head, head);

  *n_completions = count;
  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_cancel(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_destroy(fl_io_context_t* ctx)
{
  io_uring_backend_data_t* data = ctx->backend_data;

  if (!data)
    return FL_IO_E_INVALID_ARGUMENT;

  munmap(data->sq_ring.sqes, data->sqes_size);

  if (data->cq_ring_ptr != data->sq_ring_ptr)
    munmap(data->cq_ring_ptr, data->cq_ring_size);

  munmap(data->sq_ring_ptr, data->sq_ring_size);

  close(data->io_uring_fd);

  free(data);
  ctx->backend_data = NULL;
  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_associate(fl_io_context_t* ctx,
                                        void* handle)
{
  return FL_IO_E_NONE;
}

const struct fl_io_backend_vtable* fl_backend_io_uring(void)
{
  return &io_uring_vtable;
}

static fl_io_error_t io_uring_read_file(fl_io_context_t* ctx,
                                        fl_io_operation_t* op)
{
  io_uring_backend_data_t* backend_data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_user_data_t* op_data =
    (io_uring_op_user_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op = op;

  unsigned head =
    io_uring_smp_load_acquire(backend_data->sq_ring.head);
  unsigned tail = *backend_data->sq_ring.tail;
  if (tail - head >= *backend_data->sq_ring.ring_entries)
  {
    free(op_data);
    return FL_IO_E_WOULD_BLOCK;
  }

  unsigned index = tail & *backend_data->sq_ring.ring_mask;

  struct io_uring_sqe* sqe = &backend_data->sq_ring.sqes[index];
  memset(sqe, 0, sizeof(*sqe));

  /* Fill in the parameters required for the read or write
   * operation */
  sqe->opcode = IORING_OP_READ;
  sqe->fd = (int)(intptr_t)op->handle;
  sqe->addr = (uint64_t)(uintptr_t)op->buffer;
  sqe->len = op->size;
  sqe->off = 0; // TODO: Support offset??
  sqe->user_data = (uint64_t)(uintptr_t)op_data;

  backend_data->sq_ring.array[index] = index;
  tail++;

  /* Update the tail */
  io_uring_smp_store_release(backend_data->sq_ring.tail, tail);

  /*
   * Tell the kernel we have submitted an event with the
   * io_uring_enter() system call.
   * */
  int ret = io_uring_enter(backend_data->io_uring_fd, 1, 1,
                           IORING_ENTER_GETEVENTS);
  // int ret = io_uring_enter(backend_data->io_uring_fd, 1, 0,
  // 0);
  if (ret < 0)
  {
    int err = -ret;
    // free(op_data); // NOTE: If io_uring_enter() fails, that
    // does not necessarily mean the SQE has been discarded
    return map_error(err);
  }
  else if (ret == 0)
  {
    // TODO: Handle pending sqes???
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_write_file(fl_io_context_t* ctx,
                                         fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}
static fl_io_error_t io_uring_accept(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_connect(fl_io_context_t* ctx,
                                      fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_send(fl_io_context_t* ctx,
                                   fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_send_to(fl_io_context_t* ctx,
                                      fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_recv(fl_io_context_t* ctx,
                                   fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_recv_from(fl_io_context_t* ctx,
                                        fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_disconnect(fl_io_context_t* ctx,
                                         fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t io_uring_timeout(fl_io_context_t* ctx,
                                      fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

/*io_uring*/

/*
 * System call wrappers provided since glibc does not yet
 * provide wrappers for io_uring system calls.
 * */

static int io_uring_setup(unsigned entries,
                          struct io_uring_params* p)
{
  int ret;
  ret = syscall(__NR_io_uring_setup, entries, p);
  return (ret < 0) ? -errno : ret;
}

static int io_uring_enter(int ring_fd, unsigned int to_submit,
                          unsigned int min_complete,
                          unsigned int flags)
{
  int ret;
  ret = syscall(__NR_io_uring_enter, ring_fd, to_submit,
                min_complete, flags, NULL, 0);
  return (ret < 0) ? -errno : ret;
}

#endif
