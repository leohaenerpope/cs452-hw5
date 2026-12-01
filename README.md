# HW 5 - Driversity

* Author: Leo Haener-Pope
* Class: CS452 Section #002
* Semester: Fall 2026

## Overview

This is a kernel scanner that can read and write specified files in the kernel, splitting characters into tokens using a : separator character.

## Reflection

This assignment showed a lot about working with kernel level code. First a non kernel scanner prototype was made to reflect the basics of what we were going to do with the scanner. Then, in Scanner.c, an actual kernel level scanner driver was implemented. This demonstrated a lot of difficulties that working with kernel level code brings. You have to be very careful of basically everything.

I think that the system of using a VM was a little weird at first for testing and making sure that things work fast, though I installed git onto the VM to be able to just quickly git pull changes that I made on my local environment and that seemed to work pretty well with me. Also AI was helpful with code itself which is nice for this process too (it also was helpful explaining working with the VM inside of onyx). I think this was an interesting assignment and helped me learn more about working with kernel level code.

## Compiling and Using

First make sure you are in a proper virtual environment. I think that this software is mostly fine but I wouldn't risk just plain out using it on your pc's normal environment.

Inside of the Scanner folder,

first make sure getmaj has writing permission `chmod +x getmaj`,

then `make`, `make install`,

then you can run TryScanner with `make try`,

and run the scanner on a system folder with `./TryScanner < /etc/passwd | head -20`.

## Testing

After making, run `make test`, and test results for the driver will be displayed.

Running memory checks can be sort of done with `for i in 1 2 3; do make install >/dev/null && ./TestScanner | tail -1; done`, then checking the kernel history `sudo dmesg | grep Scanner | tail -20`. Some error messages may appear for invalid ioctl, there is invalid ioctl tests which can explain that.

## Results

View `transcript.txt` for results of me running through this inside of the VM.

Ultimately I think everything was hopefully okay.

## References

Claude was helpful for understanding how to go about working with the scanner and kernel, and it helped with a lot of the tests.