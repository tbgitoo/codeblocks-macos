# "EchoCon" ConPTY Sample App

Upstream sample from the Windows Terminal repository (Microsoft). Preserved verbatim
for attribution; see `PROVENANCE.md` in this directory for the Code::Blocks-local copy.

This is a very simple sample application that illustrates how to use the new Win32 Pseudo Console
(ConPTY) by:

1. Creating an input and an output pipe
1. Calling `CreatePseudoConsole()` to create a ConPTY instance attached to the other end of the pipes
1. Spawning an instance of `ping.exe` connected to the ConPTY
1. Running a thread that listens for output from `ping.exe`, writing received text to the Console

# Pre-Requirements

To build and run this sample, you must install:

* Windows 10 build 17733 or later
* Windows 10 SDK with ConPTY APIs

# Resources

For more information on the new Pseudo Console infrastructure and API, please review
[this blog post](https://devblogs.microsoft.com/commandline/windows-command-line-introducing-the-windows-pseudo-console-conpty/)