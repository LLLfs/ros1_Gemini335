"""Generate a deterministic YOLO11-shaped ONNX Constant graph, without ML dependencies."""
import argparse
import struct
from pathlib import Path


# Minimal protobuf wire encoding for the fixed messages used from onnx.proto3.
def varint(value):
    result = bytearray()
    while value >= 128:
        result.append((value & 127) | 128)
        value >>= 7
    return bytes(result + bytes([value]))


def number(field, value):
    return varint(field << 3) + varint(value)


def data(field, value):
    if isinstance(value, str):
        value = value.encode('utf-8')
    return varint((field << 3) | 2) + varint(len(value)) + value


def value_info(name, dims):
    shape = b''.join(data(1, number(1, dim)) for dim in dims)
    tensor_type = number(1, 1) + data(2, shape)  # FLOAT
    return data(1, name) + data(2, data(1, tensor_type))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output')
    args = parser.parse_args()
    # Original image 320x160 -> 640x640 letterbox (scale 2, top padding 160).
    # Two overlapping detections of the same class, plus low-score candidates.
    rows = [[320, 324], [320, 324], [160, 160], [80, 80], [0.1, 0.1], [0.9, 0.8]]
    values = [value for row in rows for value in row + [0.0] * 6]
    tensor = b''.join(number(1, dim) for dim in (1, 6, 8))
    tensor += number(2, 1) + data(9, struct.pack('<48f', *values))
    attribute = data(1, 'value') + data(5, tensor) + number(20, 4)  # TENSOR
    node = data(2, 'output0') + data(4, 'Constant') + data(5, attribute)
    graph = (data(1, node) + data(2, 'fake-yolo11')
             + data(11, value_info('images', (1, 3, 640, 640)))
             + data(12, value_info('output0', (1, 6, 8))))
    metadata = data(1, 'names') + data(2, "{0: 'first', 1: 'second'}")
    model = number(1, 8) + data(7, graph) + data(8, number(2, 12)) + data(14, metadata)
    Path(args.output).write_bytes(model)


if __name__ == '__main__':
    main()
