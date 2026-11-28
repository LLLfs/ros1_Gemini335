#!/usr/bin/env python3
import threading
import time
import unittest

import rospy
import rostest
from diagnostic_msgs.msg import DiagnosticArray, DiagnosticStatus
from sensor_msgs.msg import Image


class CameraHealthTest(unittest.TestCase):
    def setUp(self):
        self.cv = threading.Condition()
        self.latest = {}
        self.rgb = rospy.Publisher('/test_cam/fixtures/rgb', Image, queue_size=1)
        self.depth = rospy.Publisher('/fixtures/depth', Image, queue_size=1)
        self.subscribers = [
            rospy.Subscriber('/{}/gemini335_camera_node/stream_status'.format(ns),
                             DiagnosticArray, self.receive, callback_args=ns)
            for ns in ('test_cam', 'depth_only')
        ]

    def receive(self, message, namespace):
        with self.cv:
            self.latest[namespace] = {
                status.name.rsplit(': ', 1)[-1]: status for status in message.status
            }
            self.cv.notify_all()

    def wait_status(self, namespace, expected, pump=None):
        deadline = time.monotonic() + 5
        with self.cv:
            while True:
                statuses = self.latest.get(namespace, {})
                if {name: status.level for name, status in statuses.items()} == expected:
                    return statuses
                remaining = deadline - time.monotonic()
                self.assertGreater(remaining, 0, 'Unexpected {} status: {}'.format(namespace, statuses))
                if pump:
                    pump()
                self.cv.wait(min(0.05, remaining))

    @staticmethod
    def frame(encoding, step, frame_id):
        msg = Image(width=2, height=2, encoding=encoding, step=step, data=bytes(2 * step))
        msg.header.frame_id = frame_id
        return msg

    def test_wait_timeout_recover_and_remap(self):
        warn, error = DiagnosticStatus.WARN, DiagnosticStatus.ERROR
        ok, stale = DiagnosticStatus.OK, DiagnosticStatus.STALE
        self.wait_status('test_cam', {'color': warn, 'depth': warn})
        self.wait_status('depth_only', {'depth': error})
        rgb = self.frame('rgb8', 6, 'rgb_optical_frame')
        depth = self.frame('16UC1', 4, 'rgb_optical_frame')

        def publish_pair():
            self.rgb.publish(rgb)
            self.depth.publish(depth)

        result = self.wait_status('test_cam', {'color': ok, 'depth': ok}, publish_pair)
        color_values = {item.key: item.value for item in result['color'].values}
        depth_values = {item.key: item.value for item in result['depth'].values}
        self.assertEqual(color_values['topic'], '/test_cam/fixtures/rgb')
        self.assertEqual(color_values['resolution'], '2x2')
        self.assertEqual(depth_values['topic'], '/fixtures/depth')
        self.assertEqual(depth_values['encoding'], '16UC1')
        self.assertEqual(depth_values['frame_id'], 'rgb_optical_frame')
        self.wait_status('depth_only', {'depth': ok}, publish_pair)
        self.wait_status('test_cam', {'color': stale, 'depth': stale})
        self.wait_status('test_cam', {'color': ok, 'depth': ok}, publish_pair)


if __name__ == '__main__':
    rospy.init_node('test_camera_health')
    rostest.rosrun('gemini335_camera', 'camera_health', CameraHealthTest)
