<p align="center"><img src="docs/cover.png" alt="Pusa Cursor: a ginger cat in a red cape flying over green hills" width="100%"></p>

<h1 align="center">Pusa Cursor</h1>

<p align="center">A little cat that follows your mouse pointer on Windows. <em>Pusa</em> is Filipino for cat.</p>

<p align="center">
<a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-2f7d5b"></a>
<img alt="Windows 10 and 11" src="https://img.shields.io/badge/Windows-10%20%7C%2011-5b6fd6">
<img alt="Price: free" src="https://img.shields.io/badge/price-free-e4584f">
</p>

<p align="center"><strong><a href="../../releases/latest">Download the latest version</a></strong></p>

<p align="center"><strong>Developed by P. DANQUE (@krukkrukimamorz)</strong></p>

## See it move

![The cat walks beside the pointer, swats at a click, flies in slow motion, washes its face, then fades out over text](docs/demo.gif)

This animation was made with the app's own movement and drawing code, on a sample background.

## What the cat does

![Six features: flies when you're fast, swats when you click, hangs on when you drag, sleeps in one spot, does tricks by itself, fades over text](docs/features.png)

## Pick your cat and your pointer

![Six coats: ginger, tuxedo, gray, cream, calico and siamese. Six pointers: standard, yarn ball, laser dot, fish, toy mouse and feather](docs/coats-and-pointers.png)

## A simple settings window

![The settings window: where the cat stays, built-in help, coats and pointers](docs/screens.png)

Need the screen to yourself? Click **Turn off**, or press **Ctrl + Alt + P** to hide the cat.

## Small and light

| | |
|---|---|
| Download | about 0.3 MB |
| Memory | about 24 MB in our test |
| Cat resting | about 0.5% of one processor core in our test |

We measured these in a Windows simulator, so your numbers will differ.

## Is it safe?

You don't have to take our word for it:

- **The code is public.** Everything the app does is in [`src`](src).
- **It doesn't go online.** The app has no code that connects to the internet.
- **It doesn't record what you type.** It reads where the pointer is, its shape and the mouse buttons.
- **It doesn't need administrator rights.**
- **Each download has a checksum.** Compare it with `SHA256.txt` in the same release.

The app isn't signed yet, so Windows may show a "Windows protected your PC" warning. If you downloaded it from this page and want to run it, choose **More info**, then **Run anyway**.

## Install

1. Download `Pusa-Cursor-Windows.zip` from [Releases](../../releases/latest).
2. Right-click it and choose **Extract All**.
3. Open **Pusa Cursor.exe**.

It needs Windows 10 or 11, 64-bit.

**To remove it:** turn off **Start when I sign in** under **More**, click **Turn off**, then delete the folder.

## Shortcuts

| Keys | What they do |
|---|---|
| Ctrl + Alt + P | Hide the cat or bring it back |
| Ctrl + Alt + R | Rest the cat or wake it up |

## Found a problem?

[Open an issue](../../issues) and say which version of Windows you use and what the cat was doing.

## Build it yourself

On Linux or WSL:

```bash
sudo apt install g++-mingw-w64-x86-64
bash build.sh
```

| File | What's inside |
|---|---|
| `src/cat.h` | The cat: coats, poses, movement and pointer toys |
| `src/main.cpp` | Windows, menus, settings and sounds |

## License

The code and the cat are under the [MIT License](LICENSE): you can use, change and share them if you keep the credit.

The fonts, Nunito and Baloo 2, are under the SIL Open Font License. See `licenses`.
