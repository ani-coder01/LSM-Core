import socket
import struct
import time

OP_GET = 0x01
OP_PUT = 0x02
OP_DELETE = 0x03

STATUS_OK = 0x00
STATUS_NOT_FOUND = 0x01
STATUS_ERROR = 0x02

class KVClient:
    def __init__(self, host='127.0.0.1', port=8080):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.connect((host, port))
        
    def _send_req(self, req_bytes):
        msg_size = len(req_bytes)
        # Send length prefix as little-endian unsigned int
        self.sock.sendall(struct.pack('<I', msg_size))
        self.sock.sendall(req_bytes)
        
    def _recv_res(self):
        len_data = self.sock.recv(4)
        if not len_data or len(len_data) < 4:
            return None, b""
        msg_size = struct.unpack('<I', len_data)[0]
        
        payload = b""
        while len(payload) < msg_size:
            chunk = self.sock.recv(msg_size - len(payload))
            if not chunk: break
            payload += chunk
            
        status = payload[0]
        value = payload[1:]
        return status, value

    def put(self, key: str, value: str):
        kb = key.encode()
        vb = value.encode()
        
        # Format: Opcode(1) | KeyLen(4) | Key | ValLen(4) | Val
        req = struct.pack('<BI', OP_PUT, len(kb)) + kb + struct.pack('<I', len(vb)) + vb
        self._send_req(req)
        status, _ = self._recv_res()
        return status == STATUS_OK
        
    def get(self, key: str):
        kb = key.encode()
        req = struct.pack('<BI', OP_GET, len(kb)) + kb
        self._send_req(req)
        status, val = self._recv_res()
        if status == STATUS_OK:
            return val.decode()
        return None
        
    def delete(self, key: str):
        kb = key.encode()
        req = struct.pack('<BI', OP_DELETE, len(kb)) + kb
        self._send_req(req)
        status, _ = self._recv_res()
        return status == STATUS_OK

if __name__ == "__main__":
    print("Connecting to KV Server...")
    client = KVClient()
    
    print("PUT 'hello' -> 'world'")
    assert client.put("hello", "world")
    
    print("GET 'hello':", client.get("hello"))
    assert client.get("hello") == "world"
    
    print("PUT 'foo' -> 'bar'")
    client.put("foo", "bar")
    
    print("DELETE 'hello'")
    client.delete("hello")
    assert client.get("hello") is None
    
    print("GET 'foo':", client.get("foo"))
    
    # Stress test
    print("Running stress puts to trigger memtable flush...")
    start = time.time()
    for i in range(10000):
        client.put(f"key{i}", f"val{i}")
    print(f"10000 PUTs took {time.time() - start:.2f}s")
    
    print("Validating stress GETs...")
    assert client.get("key9999") == "val9999"
    assert client.get("key5000") == "val5000"
    print("All tests passed! Data is persisting properly.")
