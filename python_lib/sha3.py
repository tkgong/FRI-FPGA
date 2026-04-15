import hashlib

def sha3_256(data: bytes) -> bytes:
    return hashlib.sha3_256(data).digest()

def commit(messages: list[bytes], depth: int) -> bytes:
    """
    Build a SHA3-256 Merkle tree and return the root.
    
    Args:
        messages: List of 32-byte (256-bit) messages as leaves
        depth: Tree depth (number of levels, 2^depth leaves)
    
    Returns:
        32-byte Merkle root
    """
    num_leaves = 1 << depth  # 2^depth
    
    # Pad messages to fill all leaves (use zeros for missing)
    leaves = []
    for i in range(num_leaves):
        if i < len(messages):
            leaves.append(messages[i])
        else:
            leaves.append(bytes(32))  # Zero padding
    
    # Build tree bottom-up
    current_level = leaves
    
    for d in range(depth):
        next_level = []
        for i in range(0, len(current_level), 2):
            left = current_level[i]
            right = current_level[i + 1]
            parent = sha3_256(left + right)  # Hash concatenation
            next_level.append(parent)
        current_level = next_level
    
    return current_level[0]  # Root


if __name__ == "__main__":
    depth = 4  # 16 leaves
    messages = [i.to_bytes(32, 'little') for i in range(16)]
    
    # Print input messages
    print("=== Input Messages ===")
    for i, msg in enumerate(messages):
        print(f"Leaf {i:2d}: {msg.hex()}")
    
    # Compute root
    root = commit(messages, depth)
    print(f"\n=== Merkle Root ===")
    print(f"Root: {root.hex()}")