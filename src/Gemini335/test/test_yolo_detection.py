#!/usr/bin/env python3
import time
import unittest

import rospy
import rostest
from gemini335_camera.srv import DetectImage
from sensor_msgs.msg import Image
from std_msgs.msg import Header
from vision_msgs.msg import Detection2DArray


class YoloDetectionTest(unittest.TestCase):
    def test_inference_topics_and_service(self):
        topic_out = '/yolos_detector/detections'
        annotated_out = '/yolos_detector/image_annotated'
        service = '/yolos_detector/detect'
        rospy.wait_for_service(service, timeout=12)
        detect = rospy.ServiceProxy(service, DetectImage)
        self.assertFalse(detect().success)
        self.assertEqual(rospy.get_param('/yolos_detector/class_names'), ['first', 'second'])
        detections = []
        annotations = []
        det_sub = rospy.Subscriber(topic_out, Detection2DArray, detections.append, queue_size=1)
        img_sub = rospy.Subscriber(annotated_out, Image, annotations.append, queue_size=1)
        pub = rospy.Publisher('/fixture/rgb', Image, queue_size=1)
        header = Header(stamp=rospy.Time(12, 34), frame_id='test_color_optical_frame')
        rgb = Image(header=header, height=160, width=320, encoding='rgb8', step=960,
                    data=bytes(320 * 160 * 3))
        deadline = time.monotonic() + 10
        while not (detections and annotations):
            self.assertLess(time.monotonic(), deadline, 'No detection or annotated image received')
            pub.publish(rgb)
            time.sleep(0.05)
        self.check_detection(detections[-1], header)
        self.assertEqual(annotations[-1].encoding, 'bgr8')
        self.assertTrue(any(annotations[-1].data))
        response = detect()
        self.assertTrue(response.success, response.message)
        self.check_detection(response.detections, header)
        det_sub.unregister()
        img_sub.unregister()

    def check_detection(self, message, header):
        self.assertEqual(message.header.stamp, header.stamp)
        self.assertEqual(message.header.frame_id, header.frame_id)
        self.assertEqual(len(message.detections), 1)  # The overlapping second box is suppressed.
        result = message.detections[0]
        self.assertEqual(result.results[0].id, 1)
        self.assertAlmostEqual(result.results[0].score, 0.9, places=5)
        self.assertAlmostEqual(result.bbox.center.x, 160)
        self.assertAlmostEqual(result.bbox.center.y, 80)
        self.assertAlmostEqual(result.bbox.size_x, 80)
        self.assertAlmostEqual(result.bbox.size_y, 40)


if __name__ == '__main__':
    rospy.init_node('test_yolo_detection')
    rostest.rosrun('gemini335_camera', 'yolo_detection', YoloDetectionTest)
