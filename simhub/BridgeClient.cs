// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
using System;
using System.Runtime.InteropServices;
using System.Text;

namespace SimRigVideoRouter.SimHub
{
    internal sealed class BridgeClient
    {
        internal const uint Enabled = 1, Running = 2, Busy = 4, Detected = 8,
            ProfileActive = 16, AutoSelect = 32, TelemetryLive = 64, Rejected = 128;
        private const uint Magic = 0x53560000;
        private const uint WmCopyData = 0x004A;
        [StructLayout(LayoutKind.Sequential)]
        private struct CopyData
        {
            internal UIntPtr Kind;
            internal int Bytes;
            internal IntPtr Data;
        }
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        private static extern IntPtr FindWindow(string className, string title);
        [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr SendMessageTimeout(IntPtr hwnd, uint message, UIntPtr wparam,
            ref CopyData data, uint flags, uint timeout, out UIntPtr result);

        internal bool WindowExists { get { return FindWindow("SVR_Control", null) != IntPtr.Zero; } }
        internal uint? Send(string command)
        {
            var window = FindWindow("SVR_Control", null);
            if (window == IntPtr.Zero) return null;
            byte[] bytes = Encoding.ASCII.GetBytes(command);
            if (bytes.Length == 0 || bytes.Length > 2048) return null;
            var pin = GCHandle.Alloc(bytes, GCHandleType.Pinned);
            try
            {
                var data = new CopyData { Kind = new UIntPtr(0x53565231), Bytes = bytes.Length, Data = pin.AddrOfPinnedObject() };
                UIntPtr result;
                if (SendMessageTimeout(window, WmCopyData, UIntPtr.Zero, ref data, 0x23, 1000, out result) == IntPtr.Zero)
                    return null;
                uint reply = unchecked((uint)result.ToUInt64());
                return (reply & 0xFFFF0000) == Magic ? (uint?)(reply & 0xFFFF) : null;
            }
            finally { pin.Free(); }
        }
        internal static string Hex(string value)
        {
            return BitConverter.ToString(Encoding.UTF8.GetBytes(value ?? "")).Replace("-", "").ToLowerInvariant();
        }
        internal static string Online(string game, string car, string model)
        {
            if (String.IsNullOrWhiteSpace(game)) return "OFFLINE";
            if (Encoding.UTF8.GetByteCount(game) > 128 || Encoding.UTF8.GetByteCount(car ?? "") > 256 ||
                Encoding.UTF8.GetByteCount(model ?? "") > 256) return "OFFLINE";
            return "GAME\t" + Hex(game) + "\t" + Hex(car) + "\t" + Hex(model);
        }
    }
}
