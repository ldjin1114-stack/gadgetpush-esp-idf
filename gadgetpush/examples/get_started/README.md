# Get started

The smallest program that updates itself over the internet.

1. [Create a free account](https://gadgetpush.app/signup?utm_source=idf-component&utm_medium=readme&utm_campaign=get-started) (5 boards, no credit card), add a project and copy its device key.
2. Run `idf.py set-target <your chip>` and then `idf.py menuconfig`:
   - *GadgetPush example*: the device key
   - *Example Connection Configuration*: the name and the password of your Wi-Fi
3. Run `idf.py flash monitor` once over USB. The board shows up on the page of your project with the version `1.0.0`.
4. Change something in `main/main.c`, change `PROJECT_VER` in `CMakeLists.txt` to `1.0.1` and run `idf.py build`.
5. Upload `build/get_started.bin` on the project page under the same version, `1.0.1`. Restart the board: it installs the new version and says `hello from version 1.0.1`.

The device key and your Wi-Fi password end up in the file `sdkconfig` and in the `.bin`. Keep both out of public code.
