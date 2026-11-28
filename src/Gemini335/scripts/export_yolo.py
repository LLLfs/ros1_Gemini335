#!/usr/bin/env python3
"""Export a trusted Ultralytics detection checkpoint to batch-1 FP32 ONNX."""
import argparse
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('weights', type=Path, help='Trusted local Ultralytics best.pt')
    parser.add_argument('--imgsz', default=640, type=int)
    args = parser.parse_args()
    weights = args.weights.resolve(strict=True)
    if not weights.is_file() or weights.suffix != '.pt':
        parser.error('Expected a local .pt checkpoint')
    if args.imgsz < 32 or args.imgsz % 32:
        parser.error('--imgsz must be a positive multiple of 32')
    existing = [path for path in (weights.with_suffix('.onnx'), weights.with_suffix('.names')) if path.exists()]
    if existing:
        parser.error('Output already exists; move it first: {}'.format(', '.join(map(str, existing))))

    from ultralytics import YOLO
    model = YOLO(str(weights), task='detect')
    if model.task != 'detect' or getattr(model.model, 'end2end', False):
        parser.error('Expected a standard Ultralytics object detection checkpoint, not an end-to-end head')
    names = model.names
    exported = Path(model.export(format='onnx', imgsz=args.imgsz, batch=1, opset=12,
                                 dynamic=False, simplify=False, nms=False, half=False, device='cpu'))
    labels = exported.with_suffix('.names')
    labels.write_text(''.join(str(names[i]) + '\n' for i in range(len(names))), encoding='utf-8')
    print('model_path={}'.format(exported))
    print('labels_path={}'.format(labels))


if __name__ == '__main__':
    main()
