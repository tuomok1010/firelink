#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <MSWSock.h>
#include <Windows.h>

#include "iocp_core.h"
#include "../../io_backend_error.h"

#include <stdlib.h>
#include <stdio.h>

#define FL_STATUS_END_OF_FILE (0xC0000011UL)

#define FIRELINK_SUPPORTED_WINSOCK_MINOR_VERSION (2UL)
#define FIRELINK_SUPPORTED_WINSOCK_MAJOR_VERSION (2UL)

#define FIRELINK_ACCEPT_LOCAL_ADDR_LEN                         \
  (sizeof(SOCKADDR_STORAGE) + 16)
#define FIRELINK_ACCEPT_REMOTE_ADDR_LEN                        \
  (sizeof(SOCKADDR_STORAGE) + 16)

static fl_io_error_t iocp_init(fl_io_context_t* ctx);
static fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_poll(fl_io_context_t* ctx,
                               fl_io_completion_t* completions,
                               size_t capacity, int timeout_ms,
                               int* n_completions);
static fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_destroy(fl_io_context_t* ctx);

static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                    void* handle);

static fl_io_error_t iocp_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t iocp_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t iocp_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t iocp_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t iocp_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t iocp_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t iocp_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t iocp_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);

/* IOCP helpers */
static void
iocp_process_completion(const OVERLAPPED_ENTRY* entry,
                        fl_io_completion_t* completion);
static fl_io_error_t get_extended_socket_functions(void);
static fl_io_error_t init_winsock(void);
static fl_io_error_t iocp_process_accept_addresses(
  char* local_addr_str, size_t local_addr_str_len,
  char* peer_addr_str, size_t peer_addr_str_len,
  uint16_t* local_port, uint16_t* peer_port,
  char* accept_addrs_buffer);
static fl_io_error_t
iocp_address_to_native(const fl_socket_address_t* src,
                       struct sockaddr_storage* dst,
                       socklen_t* dst_len);
static fl_io_error_t
iocp_address_from_native(const struct sockaddr_storage* src,
                         fl_socket_address_t* dst);

// Extented socket functions
static LPFN_ACCEPTEX lpfn_accept_ex;
static LPFN_GETACCEPTEXSOCKADDRS lpfn_get_accept_ex_sockaddrs;
static LPFN_CONNECTEX lpfn_connect_ex;
static LPFN_DISCONNECTEX lpfn_disconnect_ex;

typedef struct
{
  HANDLE iocp_handle;
} iocp_backend_data_t;

typedef struct
{
  OVERLAPPED ov;
  fl_io_op_type_t op_type;
  void* user_data;

  union
  {
    struct
    {
      SOCKET accept_socket;
      char address_buffer[FIRELINK_ACCEPT_LOCAL_ADDR_LEN +
                          FIRELINK_ACCEPT_REMOTE_ADDR_LEN];
    } accept;

    struct
    {
      struct sockaddr_storage dst;
    } connect;

    struct
    {
      struct sockaddr_storage addr;
      socklen_t addr_len;
    } datagram;

  } data;
} iocp_op_data_t;

static const struct fl_io_backend_vtable iocp_vtable = {
  .init = iocp_init,
  .submit = iocp_submit,
  .poll = iocp_poll,
  .cancel = iocp_cancel,
  .destroy = iocp_destroy,
  .associate = iocp_associate};

static fl_io_error_t iocp_init(fl_io_context_t* ctx)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)calloc(1, sizeof(*data));
  if (data == NULL)
    return FL_IO_E_UNKNOWN;

  data->iocp_handle =
    CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);

  if (data->iocp_handle == NULL)
  {
    DWORD err = GetLastError();
    free(data);
    return map_win_sys_error(err);
  }

  ctx->backend_data = data;

  fl_io_error_t err = init_winsock();
  if (err != FL_IO_E_NONE)
  {
    CloseHandle(data->iocp_handle);
    free(data);
    return err;
  }

  err = get_extended_socket_functions();
  if (err != FL_IO_E_NONE)
  {
    WSACleanup();
    CloseHandle(data->iocp_handle);
    free(data);
    return err;
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{
  fl_io_error_t res = FL_IO_E_UNKNOWN;
  switch (op->type)
  {
    case FL_IO_OP_READ:
      res = iocp_read_file(ctx, op);
      break;
    case FL_IO_OP_WRITE:
      res = iocp_write_file(ctx, op);
      break;
    case FL_IO_OP_ACCEPT:
      res = iocp_accept(ctx, op);
      break;
    case FL_IO_OP_CONNECT:
      res = iocp_connect(ctx, op);
      break;
    case FL_IO_OP_SEND:
      res = iocp_send(ctx, op);
      break;
    case FL_IO_OP_SEND_TO:
      res = iocp_send_to(ctx, op);
      break;
    case FL_IO_OP_RECV:
      res = iocp_recv(ctx, op);
      break;
    case FL_IO_OP_RECV_FROM:
      res = iocp_recv_from(ctx, op);
      break;
    case FL_IO_OP_DISCONNECT:
      res = iocp_disconnect(ctx, op);
      break;
    case FL_IO_OP_TIMEOUT:
      res = iocp_timeout(ctx, op);
      break;
    default:
      res = FL_IO_E_OPERATION_NOT_SUPPORTED;
      break;
  }

  return res;
}

static fl_io_error_t iocp_poll(fl_io_context_t* ctx,
                               fl_io_completion_t* completions,
                               size_t capacity, int timeout_ms,
                               int* n_completions)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;

  if (capacity == 0)
  {
    return FL_IO_E_UNKNOWN;
  }

  LPOVERLAPPED_ENTRY entries =
    (LPOVERLAPPED_ENTRY)calloc(capacity, sizeof(*entries));

  if (entries == NULL)
  {
    return FL_IO_E_UNKNOWN;
  }

  ULONG removed = 0;
  BOOL res = GetQueuedCompletionStatusEx(
    data->iocp_handle, entries, (ULONG)capacity, &removed,
    (DWORD)timeout_ms, FALSE);

  if (res != TRUE)
  {
    DWORD err = GetLastError();
    free(entries);

    if (err == WAIT_TIMEOUT)
    {
      *n_completions = 0;
      return FL_IO_E_NONE;
    }

    return map_win_sys_error(err);
  }

  for (unsigned int i = 0; i < removed; ++i)
  {
    iocp_process_completion(&entries[i], &completions[i]);
  }

  *n_completions = (int)removed;
  free(entries);
  return FL_IO_E_NONE;
}

static void
iocp_process_completion(const OVERLAPPED_ENTRY* entry,
                        fl_io_completion_t* completion)
{
  LPOVERLAPPED ov = entry->lpOverlapped;
  fprintf(stderr,
          "IOCP completion: status=0x%08lX, bytes=%lu\n",
          (unsigned long)ov->Internal,
          (unsigned long)entry->dwNumberOfBytesTransferred);

  iocp_op_data_t* op_data = (iocp_op_data_t*)ov;
  completion->type = op_data->op_type;
  completion->user_data = op_data->user_data;

  switch (op_data->op_type)
  {
    case FL_IO_OP_READ:
    {
      if (ov->Internal == FL_STATUS_END_OF_FILE)
      {
        // EOF is a successful zero-byte read.
        completion->result = FL_IO_E_NONE;
        completion->data.file.bytes_transferred = 0;
      }
      else
      {
        completion->result =
          map_win_ntstatus((int)ov->Internal);

        completion->data.file.bytes_transferred =
          entry->dwNumberOfBytesTransferred;
      }
    }
    break;

    case FL_IO_OP_WRITE:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);
      completion->data.file.bytes_transferred =
        entry->dwNumberOfBytesTransferred;
    }
    break;

    // TODO: Support data transfer during accept???
    case FL_IO_OP_ACCEPT:
    {
      SOCKET listening_socket =
        (SOCKET)(uintptr_t)entry->lpCompletionKey;
      SOCKET accept_socket = op_data->data.accept.accept_socket;

      completion->result = map_win_ntstatus((int)ov->Internal);
      if (completion->result != FL_IO_E_NONE)
      {
        closesocket(accept_socket);
        break;
      }

      // Update context
      if (setsockopt(accept_socket, SOL_SOCKET,
                     SO_UPDATE_ACCEPT_CONTEXT,
                     (char*)(&listening_socket),
                     sizeof(listening_socket)) == SOCKET_ERROR)
      {
        completion->result =
          map_winsock_error(WSAGetLastError());
        closesocket(accept_socket);
        break;
      }

      char local_addr_str[INET6_ADDRSTRLEN];
      char peer_addr_str[INET6_ADDRSTRLEN];
      memset(local_addr_str, 0, INET6_ADDRSTRLEN);
      memset(peer_addr_str, 0, INET6_ADDRSTRLEN);

      uint16_t local_port = 0;
      uint16_t peer_port = 0;

      completion->result = iocp_process_accept_addresses(
        local_addr_str, INET6_ADDRSTRLEN, peer_addr_str,
        INET6_ADDRSTRLEN, &local_port, &peer_port,
        op_data->data.accept.address_buffer);
      if (completion->result != FL_IO_E_NONE)
      {
        closesocket(accept_socket);
        break;
      }

      fprintf(
        stdout, "%s:%d accepted a connection from %s:%d\n",
        local_addr_str, local_port, peer_addr_str, peer_port);

      completion->data.accept.socket =
        (void*)(uintptr_t)accept_socket;
    }
    break;

    // TODO: Support data transfer during connect???
    case FL_IO_OP_CONNECT:
    {
      SOCKET connecting_socket =
        (SOCKET)(uintptr_t)entry->lpCompletionKey;

      completion->result = map_win_ntstatus((int)ov->Internal);
      if (completion->result != FL_IO_E_NONE)
      {
        break;
      }

      // Update context
      if (setsockopt(connecting_socket, SOL_SOCKET,
                     SO_UPDATE_CONNECT_CONTEXT, NULL,
                     0) == SOCKET_ERROR)
      {
        completion->result =
          map_winsock_error(WSAGetLastError());
        break;
      }

      char dst_addr_str[INET6_ADDRSTRLEN];
      memset(dst_addr_str, 0, INET6_ADDRSTRLEN);
      uint16_t port = 0;

      if (op_data->data.connect.dst.ss_family == AF_INET)
      {
        inet_ntop(
          AF_INET,
          &((struct sockaddr_in*)&op_data->data.connect.dst)
             ->sin_addr,
          dst_addr_str, INET6_ADDRSTRLEN);

        port = ntohs(
          ((struct sockaddr_in*)&op_data->data.connect.dst)
            ->sin_port);
      }
      else if (op_data->data.connect.dst.ss_family == AF_INET6)
      {
        inet_ntop(
          AF_INET6,
          &((struct sockaddr_in6*)&op_data->data.connect.dst)
             ->sin6_addr,
          dst_addr_str, INET6_ADDRSTRLEN);

        port = ntohs(
          ((struct sockaddr_in6*)&op_data->data.connect.dst)
            ->sin6_port);
      }

      fprintf(stdout, "Connected to %s:%d\n", dst_addr_str,
              port);
    }
    break;

    case FL_IO_OP_SEND:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);
      if (completion->result != FL_IO_E_NONE)
      {
        break;
      }

      completion->data.stream.bytes_transferred =
        entry->dwNumberOfBytesTransferred;
    }
    break;

    case FL_IO_OP_SEND_TO:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);
      if (completion->result != FL_IO_E_NONE)
      {
        break;
      }

      completion->data.stream.bytes_transferred =
        entry->dwNumberOfBytesTransferred;
    }
    break;

    case FL_IO_OP_RECV:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);

      completion->data.stream.bytes_transferred =
        entry->dwNumberOfBytesTransferred;
    }
    break;

    case FL_IO_OP_RECV_FROM:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);

      completion->data.stream.bytes_transferred =
        entry->dwNumberOfBytesTransferred;

      completion->result = iocp_address_from_native(
        &op_data->data.datagram.addr,
        &completion->data.datagram.address);
    }
    break;

    default:
      break;
  }

  // Free backend specific operation data.
  // The fl_io_operation_t* op -field will remain valid (user
  // owns it).
  free(op_data);
}

static fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_destroy(fl_io_context_t* ctx)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;
  CloseHandle(data->iocp_handle);
  free(ctx->backend_data);
  ctx->backend_data = NULL;

  if (WSACleanup() == SOCKET_ERROR)
  {
    return map_winsock_error(WSAGetLastError());
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                    void* handle)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;

  HANDLE res = CreateIoCompletionPort(
    (HANDLE)handle, data->iocp_handle, (ULONG_PTR)handle, 0);

  if (res == NULL)
  {
    DWORD err = GetLastError();
    return map_win_sys_error(err);
  }

  return FL_IO_E_NONE;
}

const struct fl_io_backend_vtable* fl_backend_iocp(void)
{
  return &iocp_vtable;
}

static fl_io_error_t iocp_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->ov.Offset =
    (DWORD)(op->data.file.offset & 0xFFFFFFFFULL);
  op_data->ov.OffsetHigh = (DWORD)(op->data.file.offset >> 32);
  BOOL res = ReadFile((HANDLE)op->handle, op->data.file.buffer,
                      op->data.file.size, NULL, &op_data->ov);
  if (res != TRUE)
  {
    DWORD err = GetLastError();
    if (err != WSA_IO_PENDING)
    {
      free(op_data);
      return map_win_sys_error(err);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->ov.Offset =
    (DWORD)(op->data.file.offset & 0xFFFFFFFFULL);
  op_data->ov.OffsetHigh = (DWORD)(op->data.file.offset >> 32);
  BOOL res = WriteFile((HANDLE)op->handle, op->data.file.buffer,
                       op->data.file.size, NULL, &op_data->ov);
  if (res != TRUE)
  {
    DWORD err = GetLastError();
    if (err != WSA_IO_PENDING)
    {
      free(op_data);
      return map_win_sys_error(err);
    }
  }

  return FL_IO_E_NONE;
}
static fl_io_error_t iocp_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  SOCKET s = (SOCKET)(uintptr_t)op->handle;
  WSAPROTOCOL_INFOW info;
  memset(&info, 0, sizeof(info));
  int opt_len = sizeof(info);

  if (getsockopt(s, SOL_SOCKET, SO_PROTOCOL_INFO,
                 (char*)(&info), &opt_len) != 0)
  {
    int err = WSAGetLastError();
    free(op_data);
    return map_winsock_error(err);
  }

  // Create the accept socket
  op_data->data.accept.accept_socket =
    WSASocketW(0, 0, 0, &info, 0, WSA_FLAG_OVERLAPPED);
  if (op_data->data.accept.accept_socket == INVALID_SOCKET)
  {
    int err = WSAGetLastError();
    free(op_data);
    return map_winsock_error(err);
  }

  // Associate accept socket with the IO completion port
  HANDLE res = CreateIoCompletionPort(
    (HANDLE)op_data->data.accept.accept_socket,
    ((iocp_backend_data_t*)ctx->backend_data)->iocp_handle,
    (ULONG_PTR)op_data->data.accept.accept_socket, 0);

  if (res == NULL)
  {
    DWORD err = GetLastError();
    closesocket(op_data->data.accept.accept_socket);
    free(op_data);
    return map_win_sys_error(err);
  }

  DWORD bytes_received = ULONG_MAX;
  if (lpfn_accept_ex(s, op_data->data.accept.accept_socket,
                     op_data->data.accept.address_buffer, 0,
                     FIRELINK_ACCEPT_LOCAL_ADDR_LEN,
                     FIRELINK_ACCEPT_REMOTE_ADDR_LEN,
                     &bytes_received, &op_data->ov) != TRUE)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      closesocket(op_data->data.accept.accept_socket);
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  socklen_t sock_len = sizeof(struct sockaddr_storage);
  fl_io_error_t err = iocp_address_to_native(
    &op->data.connect.address, &op_data->data.connect.dst,
    &sock_len);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  SOCKET s = (SOCKET)(uintptr_t)op->handle;

  /*
    ConnectEx requires a bound socket. Right now firelink
    assumes the socket is bound! TODO: Handle differently?
  */

  if (lpfn_connect_ex(
        s, (struct sockaddr*)&op_data->data.connect.dst,
        sock_len, NULL, 0, NULL, &op_data->ov) != TRUE)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  SOCKET s = (SOCKET)(uintptr_t)op->handle;
  DWORD flags = 0;
  WSABUF wsa_buf = {.buf = op->data.stream.buffer,
                    .len = op->data.stream.size};

  int res =
    WSASend(s, &wsa_buf, 1, NULL, flags, &op_data->ov, NULL);

  if (res == SOCKET_ERROR)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->data.datagram.addr_len =
    sizeof(struct sockaddr_storage);

  fl_io_error_t err = iocp_address_to_native(
    &op->data.datagram.address, &op_data->data.datagram.addr,
    &op_data->data.datagram.addr_len);
  if (err != FL_IO_E_NONE)
  {
    free(op_data);
    return err;
  }

  SOCKET s = (SOCKET)(uintptr_t)op->handle;
  DWORD flags = 0;
  WSABUF wsa_buf = {.buf = op->data.datagram.buffer,
                    .len = op->data.datagram.size};

  int res = WSASendTo(s, &wsa_buf, 1, NULL, flags,
                      (PSOCKADDR)&op_data->data.datagram.addr,
                      op_data->data.datagram.addr_len,
                      &op_data->ov, NULL);

  if (res == SOCKET_ERROR)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;

  SOCKET s = (SOCKET)(uintptr_t)op->handle;
  DWORD flags = 0;
  WSABUF wsa_buf = {.buf = (CHAR*)op->data.stream.buffer,
                    .len = (ULONG)op->data.stream.size};

  int res =
    WSARecv(s, &wsa_buf, 1, NULL, &flags, &op_data->ov, NULL);
  if (res == SOCKET_ERROR)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  iocp_op_data_t* op_data =
    (iocp_op_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op_type = op->type;
  op_data->user_data = op->user_data;
  op_data->data.datagram.addr_len =
    sizeof(struct sockaddr_storage);

  SOCKET s = (SOCKET)(uintptr_t)op->handle;
  DWORD flags = 0;
  WSABUF wsa_buf = {.buf = op->data.datagram.buffer,
                    .len = op->data.datagram.size};

  int res = WSARecvFrom(
    s, &wsa_buf, 1, NULL, &flags,
    (LPSOCKADDR)&op_data->data.datagram.addr,
    &op_data->data.datagram.addr_len, &op_data->ov, NULL);

  if (res == SOCKET_ERROR)
  {
    int error = WSAGetLastError();
    if (error != WSA_IO_PENDING)
    {
      free(op_data);
      return map_winsock_error(error);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t get_extended_socket_functions(void)
{
  fl_io_error_t err = FL_IO_E_NONE;
  DWORD dw_bytes_returned = 0;

  // create a dummy socket
  SOCKET dummy_socket = WSASocketW(
    AF_INET, SOCK_STREAM, 0, NULL, 0, WSA_FLAG_OVERLAPPED);
  if (dummy_socket == INVALID_SOCKET)
  {
    err = map_winsock_error(WSAGetLastError());
    return err;
  }

  // retrieve pointer to the AcceptEx function
  {
    GUID guid = WSAID_ACCEPTEX;
    if (WSAIoctl(dummy_socket,
                 SIO_GET_EXTENSION_FUNCTION_POINTER, &guid,
                 sizeof(guid), &lpfn_accept_ex,
                 sizeof(lpfn_accept_ex), &dw_bytes_returned,
                 NULL, NULL) != 0)
    {
      err = map_winsock_error(WSAGetLastError());
      closesocket(dummy_socket);
      return err;
    }
  }

  // retrieve pointer to the GetAcceptExSockaddrs function
  {
    GUID guid = WSAID_GETACCEPTEXSOCKADDRS;
    if (WSAIoctl(dummy_socket,
                 SIO_GET_EXTENSION_FUNCTION_POINTER, &guid,
                 sizeof(guid), &lpfn_get_accept_ex_sockaddrs,
                 sizeof(lpfn_get_accept_ex_sockaddrs),
                 &dw_bytes_returned, NULL, NULL) != 0)
    {
      err = map_winsock_error(WSAGetLastError());
      closesocket(dummy_socket);
      return err;
    }
  }

  // retrieve pointer to the ConnectEx function
  {
    GUID guid = WSAID_CONNECTEX;
    if (WSAIoctl(dummy_socket,
                 SIO_GET_EXTENSION_FUNCTION_POINTER, &guid,
                 sizeof(guid), &lpfn_connect_ex,
                 sizeof(lpfn_connect_ex), &dw_bytes_returned,
                 NULL, NULL) != 0)
    {
      err = map_winsock_error(WSAGetLastError());
      closesocket(dummy_socket);
      return err;
    }
  }

  // retrieve pointer to the DisconnectEx function
  {
    GUID guid = WSAID_DISCONNECTEX;
    if (WSAIoctl(dummy_socket,
                 SIO_GET_EXTENSION_FUNCTION_POINTER, &guid,
                 sizeof(guid), &lpfn_disconnect_ex,
                 sizeof(lpfn_disconnect_ex), &dw_bytes_returned,
                 NULL, NULL) != 0)
    {
      err = map_winsock_error(WSAGetLastError());
      closesocket(dummy_socket);
      return err;
    }
  }

  if (closesocket(dummy_socket) != 0)
  {
    err = map_winsock_error(WSAGetLastError());
    return err;
  }

  return err;
}

static fl_io_error_t init_winsock(void)
{
  WSADATA wsa_data;
  memset(&wsa_data, 0, sizeof(wsa_data));

  WORD winsock_version_requested =
    MAKEWORD(FIRELINK_SUPPORTED_WINSOCK_MAJOR_VERSION,
             FIRELINK_SUPPORTED_WINSOCK_MINOR_VERSION);

  int res = WSAStartup(winsock_version_requested, &wsa_data);
  if (res != 0)
  {
    return map_winsock_error(res);
  }
  else if (wsa_data.wVersion != winsock_version_requested)
  {
    WSACleanup();
    return FL_IO_E_NOT_SUPPORTED;
  }

  if (wsa_data.wHighVersion != wsa_data.wVersion)
  {
    // Newer winsock version available TODO: Log?
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_process_accept_addresses(
  char* local_addr_str, size_t local_addr_str_len,
  char* peer_addr_str, size_t peer_addr_str_len,
  uint16_t* local_port, uint16_t* peer_port,
  char* accept_addrs_buffer)
{
  // Get acceptEx addresses
  LPSOCKADDR local_addr_ptr = NULL;
  LPSOCKADDR peer_addr_ptr = NULL;
  int local_addr_len_out =
    0; // filled by get_accept_ex_sockaddrs
  int peer_addr_len_out =
    0; // filled by get_accept_ex_sockaddrs

  lpfn_get_accept_ex_sockaddrs(
    accept_addrs_buffer, 0, FIRELINK_ACCEPT_LOCAL_ADDR_LEN,
    FIRELINK_ACCEPT_REMOTE_ADDR_LEN, &local_addr_ptr,
    &local_addr_len_out, &peer_addr_ptr, &peer_addr_len_out);

  if (local_addr_ptr == NULL || peer_addr_ptr == NULL)
  {
    return FL_IO_E_UNKNOWN;
  }
  else
  {
    if (local_addr_ptr->sa_family == AF_INET)
    {
      if (inet_ntop(
            AF_INET,
            &((struct sockaddr_in*)local_addr_ptr)->sin_addr,
            local_addr_str, local_addr_str_len) == NULL)
      {
        return map_winsock_error(WSAGetLastError());
      }

      *local_port =
        ntohs(((struct sockaddr_in*)local_addr_ptr)->sin_port);
    }
    else if (local_addr_ptr->sa_family == AF_INET6)
    {
      if (inet_ntop(
            AF_INET6,
            &((struct sockaddr_in6*)local_addr_ptr)->sin6_addr,
            local_addr_str, local_addr_str_len) == NULL)
      {
        return map_winsock_error(WSAGetLastError());
      }

      *local_port = ntohs(
        ((struct sockaddr_in6*)local_addr_ptr)->sin6_port);
    }
    else
    {
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
    }

    if (peer_addr_ptr->sa_family == AF_INET)
    {
      if (inet_ntop(
            AF_INET,
            &((struct sockaddr_in*)peer_addr_ptr)->sin_addr,
            peer_addr_str, peer_addr_str_len) == NULL)
      {
        return map_winsock_error(WSAGetLastError());
      }

      *peer_port =
        ntohs(((struct sockaddr_in*)peer_addr_ptr)->sin_port);
    }
    else if (peer_addr_ptr->sa_family == AF_INET6)
    {
      if (inet_ntop(
            AF_INET6,
            &((struct sockaddr_in6*)peer_addr_ptr)->sin6_addr,
            peer_addr_str, peer_addr_str_len) == NULL)
      {
        return map_winsock_error(WSAGetLastError());
      }

      *peer_port =
        ntohs(((struct sockaddr_in6*)peer_addr_ptr)->sin6_port);
    }
    else
    {
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t
iocp_address_to_native(const fl_socket_address_t* src,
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
iocp_address_from_native(const struct sockaddr_storage* src,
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
