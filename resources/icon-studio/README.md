# Create the Windows icon

Edit `icon.html`. The script renders it at 512x512 using Edge or Chrome, then Pillow converts it into a transparent, multi-size `.ico`.

`html_to_ico.py` requires Python 3.8 or later.

Install Pillow if needed:

```powershell
python -m pip install Pillow
```

From the project root, generate the icon used by the app:

```powershell
python .\resources\icon-studio\html_to_ico.py --output .\resources\Videam.ico
```
