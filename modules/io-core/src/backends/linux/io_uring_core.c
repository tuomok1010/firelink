#if defined(__linux__)
#include "io_uring_core.h"
#include "../../io_backend_error.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stdatomic.h>
#include <linux/io_uring.h>
#include <sys/socket.h>
#include <netinet/in.h>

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
  uint32_t features;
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
  fl_io_op_type_t op_type;
  void* user_data;

  union
  {
    struct
    {
      int accept_socket;
      struct sockaddr_storage addr;
      socklen_t addr_len;
    } accept;

    struct
    {
      struct sockaddr_storage addr;
      socklen_t addr_len;
    } connect;

    struct
    {
      struct sockaddr_storage addr;
      socklen_t addr_len;
      struct iovec vec;
      struct msghdr hdr;
    } datagram;

  } data;
} io_uring_op_data_t;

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

/*
  Helpers for working with io_uring
 */
static void
io_uring_process_completion(const struct io_uring_cqe* cqe,
                            fl_io_completion_t* completion);

static int io_uring_setup(unsigned entries,
                          struct io_uring_params* p);

static int io_uring_enter(unsigned int fd,
                          unsigned int to_submit,
                          unsigned int min_complete,
                          unsigned int flags);

static int io_uring_enter_ext(unsigned int fd,
                              unsigned int to_submit,
                              unsigned int min_complete,
                              unsigned int flags,
                              const void* arg, size_t argsz);

static fl_io_error_t
io_uring_queue_sqe(io_uring_sq_ring_t* sq_ring,
                   const struct io_uring_sqe* sqe);

static fl_io_error_t
io_uring_flush_sq(int ring_fd, io_uring_sq_ring_t* sq_ring);

static fl_io_error_t
io_uring_wait_timeout(io_uring_backend_data_t* data,
                      int timeout_ms);

static fl_io_error_t
io_uring_wait(io_uring_backend_data_t* data, int timeout_ms);

static fl_io_error_t
io_uring__address_to_native(const fl_socket_address_t* src,
                            struct sockaddr_storage* dst,
                            socklen_t* dst_len);

static fl_io_error_t
io_uring_address_from_native(const struct sockaddr_storage* src,
                             fl_socket_address_t* dst);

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
    return map_errno(err);
  }

  // Save supported kernel features.
  data->features = p.features;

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
    return map_errno(err);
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
      return map_errno(err);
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
    return map_errno(err);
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

  unsigned head = *data->cq_ring.head;
  unsigned tail = io_uring_smp_load_acquire(data->cq_ring.tail);

  /*
   * If no completions available, wait for timeout_ms.
   */
  if (head == tail && timeout_ms != 0)
  {
    fl_io_error_t err = io_uring_wait(data, timeout_ms);
    if (err != FL_IO_E_NONE)
      return err;
    /*
     * Refresh the CQ tail after waiting.
     * The kernel may have published new CQEs.
     */
    tail = io_uring_smp_load_acquire(data->cq_ring.tail);
  }

  unsigned int count = 0;
  /* Loop until ring buffer is empty or capacity reached */
  while (head != tail && count < capacity)
  {
    /* Get the entry */
    struct io_uring_cqe* cqe =
      &data->cq_ring.cqes[head & (*data->cq_ring.ring_mask)];

    io_uring_process_completion(cqe, &completions[count]);

    ++count;
    ++head;
  }

  /* Write barrier so that update to the head are made visible
   */
  io_uring_smp_store_release(data->cq_ring.head, head);

  *n_completions = count;
  return FL_IO_E_NONE;
}

static void
io_uring_process_completion(const struct io_uring_cqe* cqe,
                            fl_io_completion_t* completion)
{
  io_uring_op_data_t* op_data =
    (io_uring_op_data_t*)cqe->user_data;

  completion->result = FL_IO_E_NONE;
  completion->type = op_data->op_type;
  completion->user_data = op_data->user_data;

  switch (op_data->op_type)
  {
    case FL_IO_OP_READ:
    case FL_IO_OP_WRITE:
    {
      completion->data.file.bytes_transferred = cqe->res;
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        completion->data.file.bytes_transferred = 0;
        break;
      }
    }
    break;

    // TODO: Support data transfer during accept???
    case FL_IO_OP_ACCEPT:
    {
      completion->data.accept.socket =
        (void*)(intptr_t)cqe->res;
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        completion->data.accept.socket = (void*)(intptr_t)-1;
        break;
      }
    }
    break;

    // TODO: Support data transfer during connect???
    case FL_IO_OP_CONNECT:
    {
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        break;
      }
    }
    break;

    case FL_IO_OP_SEND:
    case FL_IO_OP_RECV:
    {
      completion->data.stream.bytes_transferred = cqe->res;
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        completion->data.stream.bytes_transferred = 0;
        break;
      }
    }
    break;

    case FL_IO_OP_SEND_TO:
    {
      completion->data.datagram.bytes_transferred = cqe->res;
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        completion->data.datagram.bytes_transferred = 0;
        break;
      }
    }
    break;

    case FL_IO_OP_RECV_FROM:
    {
      completion->data.datagram.bytes_transferred = cqe->res;
      if (cqe->res < 0)
      {
        completion->result = map_errno(-cqe->res);
        completion->data.datagram.bytes_transferred = 0;
        break;
      }

      completion->result = io_uring_address_from_native(
        &op_data->data.datagram.addr,
        &completion->data.datagram.address);
    }
    break;

    default:
      break;
  }

  free(op_data);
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
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.file.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_READ;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)op->data.file.buffer;
  sqe.len = (uint32_t)op->data.file.size;
  sqe.off = op->data.file.offset;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_write_file(fl_io_context_t* ctx,
                                         fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.file.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_WRITE;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)op->data.file.buffer;
  sqe.len = (uint32_t)op->data.file.size;
  sqe.off = op->data.file.offset;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_accept(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->data.accept.addr_len =
    sizeof(op_data->data.accept.addr);

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_ACCEPT;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)&op_data->data.accept.addr;
  sqe.addr2 =
    (uint64_t)(uintptr_t)&op_data->data.accept.addr_len;
  sqe.accept_flags = SOCK_NONBLOCK | SOCK_CLOEXEC;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_connect(fl_io_context_t* ctx,
                                      fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  fl_io_error_t err = io_uring__address_to_native(
    &op->data.connect.address, &op_data->data.connect.addr,
    &op_data->data.connect.addr_len);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_CONNECT;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)&op_data->data.connect.addr;
  sqe.off = op_data->data.connect.addr_len;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_send(fl_io_context_t* ctx,
                                   fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.stream.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_SEND;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)op->data.stream.buffer;
  sqe.len = (uint32_t)op->data.stream.size;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_send_to(fl_io_context_t* ctx,
                                      fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.datagram.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  fl_io_error_t err = io_uring__address_to_native(
    &op->data.datagram.address, &op_data->data.datagram.addr,
    &op_data->data.datagram.addr_len);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  op_data->data.datagram.vec.iov_base =
    op->data.datagram.buffer;
  op_data->data.datagram.vec.iov_len = op->data.datagram.size;

  struct msghdr* hdr = &op_data->data.datagram.hdr;
  hdr->msg_name = &op_data->data.datagram.addr;
  hdr->msg_namelen = op_data->data.datagram.addr_len;
  hdr->msg_iov = &op_data->data.datagram.vec;
  hdr->msg_iovlen = 1;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_SENDMSG;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)hdr;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_recv(fl_io_context_t* ctx,
                                   fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.stream.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));

  sqe.opcode = IORING_OP_RECV;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)op->data.stream.buffer;
  sqe.len = (uint32_t)op->data.stream.size;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t io_uring_recv_from(fl_io_context_t* ctx,
                                        fl_io_operation_t* op)
{
  io_uring_backend_data_t* data =
    (io_uring_backend_data_t*)ctx->backend_data;

  if (op->data.datagram.size > UINT32_MAX)
    return FL_IO_E_INVALID_ARGUMENT;

  io_uring_op_data_t* op_data = calloc(1, sizeof(*op_data));

  if (!op_data)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->data.datagram.addr_len =
    sizeof(struct sockaddr_storage);
  op_data->data.datagram.vec.iov_base =
    op->data.datagram.buffer;
  op_data->data.datagram.vec.iov_len = op->data.datagram.size;

  struct msghdr* hdr = &op_data->data.datagram.hdr;
  hdr->msg_name = &op_data->data.datagram.addr;
  hdr->msg_namelen = op_data->data.datagram.addr_len;
  hdr->msg_iov = &op_data->data.datagram.vec;
  hdr->msg_iovlen = 1;

  struct io_uring_sqe sqe;
  memset(&sqe, 0, sizeof(sqe));
  sqe.opcode = IORING_OP_RECVMSG;
  sqe.fd = (int)(intptr_t)op->handle;
  sqe.addr = (uint64_t)(uintptr_t)hdr;
  sqe.user_data = (uint64_t)(uintptr_t)op_data;

  fl_io_error_t err = io_uring_queue_sqe(&data->sq_ring, &sqe);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  /*
   * Firelink now owns the queued operation.
   *
   * flush_sq() errors must not cause op_data to be
   * freed while the SQE remains published.
   */
  err = io_uring_flush_sq(data->io_uring_fd, &data->sq_ring);
  if (err != FL_IO_E_NONE)
  {
    /*
     * TODO:
     * Track the pending operation and retry submission,
     * or safely cancel it before reporting failure.
     *
     * Returning an error here is only safe if the
     * API explicitly documents that the operation
     * may still be pending.
     */
    return err;
  }

  return FL_IO_E_NONE;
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

static int io_uring_enter(unsigned int fd,
                          unsigned int to_submit,
                          unsigned int min_complete,
                          unsigned int flags)
{
  return io_uring_enter_ext(fd, to_submit, min_complete, flags,
                            NULL, 0);
}

static int io_uring_enter_ext(unsigned int fd,
                              unsigned int to_submit,
                              unsigned int min_complete,
                              unsigned int flags,
                              const void* arg, size_t argsz)
{
  int ret = syscall(__NR_io_uring_enter, fd, to_submit,
                    min_complete, flags, arg, argsz);

  if (ret < 0)
    return -errno;

  return ret;
}

static fl_io_error_t
io_uring_queue_sqe(io_uring_sq_ring_t* sq_ring,
                   const struct io_uring_sqe* sqe)
{
  unsigned head = io_uring_smp_load_acquire(sq_ring->head);
  unsigned tail = *sq_ring->tail;

  if (tail - head >= *sq_ring->ring_entries)
    return FL_IO_E_WOULD_BLOCK;

  unsigned index = tail & *sq_ring->ring_mask;

  sq_ring->sqes[index] = *sqe;
  sq_ring->array[index] = index;

  io_uring_smp_store_release(sq_ring->tail, tail + 1);

  return FL_IO_E_NONE;
}

static fl_io_error_t
io_uring_flush_sq(int ring_fd, io_uring_sq_ring_t* sq_ring)
{
  unsigned head = io_uring_smp_load_acquire(sq_ring->head);
  unsigned tail = *sq_ring->tail;
  unsigned pending = tail - head;

  if (pending == 0)
    return FL_IO_E_NONE;

  int ret = io_uring_enter(ring_fd, pending, 0, 0);

  if (ret < 0)
    return map_errno(-ret);

  return FL_IO_E_NONE;
}

static fl_io_error_t
io_uring_wait_timeout(io_uring_backend_data_t* data,
                      int timeout_ms)
{
  if (timeout_ms < 0)
    return FL_IO_E_INVALID_ARGUMENT;

  if (!(data->features & IORING_FEAT_EXT_ARG))
    return FL_IO_E_NOT_SUPPORTED;

  struct __kernel_timespec ts = {
    .tv_sec = timeout_ms / 1000,
    .tv_nsec = (timeout_ms % 1000) * 1000000LL};

  struct io_uring_getevents_arg arg;
  memset(&arg, 0, sizeof(arg));
  arg.ts = (uint64_t)(uintptr_t)&ts;

  int ret = io_uring_enter_ext(data->io_uring_fd, 0, 1,
                               IORING_ENTER_GETEVENTS |
                                 IORING_ENTER_EXT_ARG,
                               &arg, sizeof(arg));
  if (ret < 0)
  {
    int err = -ret;
    if (err == ETIME)
      return FL_IO_E_NONE;
    return map_errno(err);
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t
io_uring_wait(io_uring_backend_data_t* data, int timeout_ms)
{
  if (timeout_ms < -1)
    return FL_IO_E_INVALID_ARGUMENT;

  if (timeout_ms == 0)
    return FL_IO_E_NONE;

  if (timeout_ms > 0)
    return io_uring_wait_timeout(data, timeout_ms);

  // timeout_ms == -1: wait indefinitely.
  int ret = io_uring_enter(data->io_uring_fd, 0, 1,
                           IORING_ENTER_GETEVENTS);

  if (ret < 0)
    return map_errno(-ret);

  return FL_IO_E_NONE;
}

static fl_io_error_t
io_uring__address_to_native(const fl_socket_address_t* src,
                            struct sockaddr_storage* dst,
                            socklen_t* dst_len)
{
  memset(dst, 0, sizeof(*dst));

  switch (src->family)
  {
    case FL_IO_AF_INET:
    {
      struct sockaddr_in* addr = (struct sockaddr_in*)dst;

      addr->sin_family = AF_INET;
      addr->sin_port = htons(src->port);
      memcpy(&addr->sin_addr, src->ip.ipv4, 4);
      *dst_len = sizeof(*addr);
      return FL_IO_E_NONE;
    }

    case FL_IO_AF_INET6:
    {
      struct sockaddr_in6* addr = (struct sockaddr_in6*)dst;
      addr->sin6_family = AF_INET6;
      addr->sin6_port = htons(src->port);
      memcpy(&addr->sin6_addr, src->ip.ipv6, 16);
      *dst_len = sizeof(*addr);
      return FL_IO_E_NONE;
    }

    default:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
  }
}

static fl_io_error_t
io_uring_address_from_native(const struct sockaddr_storage* src,
                             fl_socket_address_t* dst)
{
  if (src == NULL || dst == NULL)
    return FL_IO_E_INVALID_ARGUMENT;

  memset(dst, 0, sizeof(*dst));

  switch (src->ss_family)
  {
    case AF_INET:
    {
      const struct sockaddr_in* addr =
        (const struct sockaddr_in*)src;

      dst->family = FL_IO_AF_INET;
      dst->port = ntohs(addr->sin_port);

      memcpy(dst->ip.ipv4, &addr->sin_addr,
             sizeof(dst->ip.ipv4));

      return FL_IO_E_NONE;
    }

    case AF_INET6:
    {
      const struct sockaddr_in6* addr =
        (const struct sockaddr_in6*)src;

      dst->family = FL_IO_AF_INET6;
      dst->port = ntohs(addr->sin6_port);

      memcpy(dst->ip.ipv6, &addr->sin6_addr,
             sizeof(dst->ip.ipv6));

      return FL_IO_E_NONE;
    }

    default:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
  }
}

#endif
