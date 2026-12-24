#!/usr/bin/env python3
"""Convert a downloaded Mesh Node T1 fieldtrip.dat to GPX 1.1."""

import argparse
from binascii import crc_hqx
from datetime import datetime, timezone
from pathlib import Path
from queue import Empty, Queue
import struct
import sys
import xml.etree.ElementTree as ET


HEADER = struct.Struct("<4sIQffII")
POINT = struct.Struct("<iiIiI")
NO_ELEVATION = -(1 << 31)
GPX_NAMESPACE = "http://www.topografix.com/GPX/1/1"
TRIP_PATH = b"/prefs/fieldtrip.dat"


def download(port: str) -> bytes:
    from meshtastic.protobuf.mesh_pb2 import ToRadio
    from meshtastic.protobuf.xmodem_pb2 import XModem
    from meshtastic.serial_interface import SerialInterface
    from pubsub import pub

    with SerialInterface(devPath=port, noNodes=True, timeout=15) as device:
        user = (device.getMyNodeInfo() or {}).get("user", {})
        if user.get("hwModel") != "HELTEC_MESH_NODE_T1":
            raise ValueError("The serial port did not report a Heltec Mesh Node T1")
        packets = Queue()

        def receive(packet, interface):
            if interface is device:
                packets.put(packet)

        def send(control, payload=b""):
            message = ToRadio()
            message.xmodemPacket.control = control
            message.xmodemPacket.buffer = payload
            device._sendToRadio(message)

        received = bytearray()
        expected = 1
        retries = 0
        pub.subscribe(receive, "meshtastic.xmodempacket")
        try:
            send(XModem.STX, TRIP_PATH)
            while expected <= 64:
                try:
                    packet = packets.get(timeout=5)
                except Empty as error:
                    raise ValueError("No transfer reply from the T1") from error
                if packet.control == XModem.EOT:
                    return bytes(received)
                if packet.control == XModem.NAK and expected == 1:
                    raise ValueError("The T1 could not open the saved trip")
                if packet.control != XModem.SOH:
                    raise ValueError("The T1 cancelled or rejected the transfer")
                if packet.seq != expected or crc_hqx(packet.buffer, 0) != packet.crc16:
                    retries += 1
                    if retries > 3:
                        raise ValueError("Trip packet sequence or checksum failed")
                    send(XModem.NAK)
                    continue
                received.extend(packet.buffer)
                if len(received) > HEADER.size + 128 * POINT.size:
                    raise ValueError("Saved trip exceeds its maximum file size")
                retries = 0
                expected += 1
                send(XModem.ACK)
            raise ValueError("Trip transfer exceeded its packet limit")
        finally:
            pub.unsubscribe(receive, "meshtastic.xmodempacket")


def convert(data: bytes) -> ET.ElementTree:
    if len(data) < HEADER.size:
        raise ValueError("Incomplete trip header")

    magic, count, *_stats = HEADER.unpack_from(data)
    if magic != b"FTP1" or not 1 <= count <= 128:
        raise ValueError("Unsupported trip format")
    if len(data) != HEADER.size + count * POINT.size:
        raise ValueError("Trip length does not match its point count")

    root = ET.Element("gpx", {"version": "1.1", "creator": "Mesh Node T1 Field Tools", "xmlns": GPX_NAMESPACE})
    track = ET.SubElement(root, "trk")
    ET.SubElement(track, "name").text = "Mesh Node T1 trip"
    segment = None
    previous_timestamp = 0
    for latitude, longitude, timestamp, elevation, flags in POINT.iter_unpack(data[HEADER.size:]):
        if not (-900000000 <= latitude <= 900000000 and -1800000000 <= longitude <= 1800000000):
            raise ValueError("Invalid track coordinate")
        if flags not in (0, 1) or timestamp <= previous_timestamp:
            raise ValueError("Invalid track sequence")
        previous_timestamp = timestamp
        if flags == 1:
            segment = ET.SubElement(track, "trkseg")
        if segment is None:
            raise ValueError("The first point must start a segment")

        point = ET.SubElement(segment, "trkpt", {"lat": f"{latitude / 1e7:.7f}", "lon": f"{longitude / 1e7:.7f}"})
        if elevation != NO_ELEVATION:
            ET.SubElement(point, "ele").text = str(elevation)
        ET.SubElement(point, "time").text = datetime.fromtimestamp(timestamp, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    result = ET.ElementTree(root)
    ET.indent(result)
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--input", type=Path, help="Read a previously downloaded fieldtrip.dat")
    source.add_argument("--port", help="Download the saved trip over the T1 USB serial port")
    args = parser.parse_args()
    try:
        if args.input and args.input.resolve() == args.output.resolve():
            raise ValueError("Use a different path for the GPX output")
        trip = convert(args.input.read_bytes() if args.input else download(args.port))
        with args.output.open("xb") as output:
            trip.write(output, encoding="utf-8", xml_declaration=True)
    except (ImportError, OSError, ValueError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
