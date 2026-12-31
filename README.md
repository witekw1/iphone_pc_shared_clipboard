# IPhone-PC shared clipboard

This is a small HTTP server written in C, acting as a personal tool for sending the clipboard contents from my phone to my PC. I have a Shortcut set up which sends a POST request to port 12000 on my PC, and then pipes it into the CLI command responsible for managing the clipboard on devices using Wayland.
The server sends back a minimal HTTP response. The server expects a body format of `{"msg": "{clipboard contents}"}`. 

## Requirements

- **OS**: Linux running a Wayland session (e.g., KDE Plasma on Wayland)
- **Dependencies**: wl-clipboard (provides wl-copy) and a C compiler such as gcc
- **Client**: An iPhone on the same local network with a Shortcut sending a POST request

## Iphone Shortcut setup

Create a Shortcut using the Get contents of URL action:
  - URL: http://<YOUR_PC_LAN_IP>:12000
  - Method: POST
  - Request Body: JSON
    - Add a single field named msg with its value set to Clipboard
