# ImgFS: Image-Oriented File System
***
ImgFS is a custom image storage system developed in C, inspired by Facebook's "Haystack". It allows efficient management of large volumes of images in multiple resolutions (thumbnail, small, original) within a single file, along with metadata and deduplication support.

## Context
Handling millions of images can be inefficient with traditional file systems. This project implements a simplified version of Haystack, storing multiple images in a single database file (`.imgfs`) to improve storage efficiency and access performance.

## Overview
The project consists of two main parts:  
1. **Command-Line Interface (CLI):** A utility to manage images in the `.imgfs` database. Supports operations such as add, delete, extract, and list.  
2. **Web Server:** Exposes the same operations over HTTP.

**Key concepts:**  
- File I/O and binary data manipulation in C  
- Custom metadata management and SHA-256 hashing for deduplication  
- Dynamic memory management  
- HTTP server implementation in C  

## Objectives
- List database contents (header and image metadata)  
- Create a new database  
- Add images at different resolutions  
- Delete images  
- Avoid storing duplicate images using SHA-256 hashes  

## Step 1: ImgFS Format
- **Data Structures:** Define structures to represent the ImgFS database.  
- **CLI Parsing:** Handle command-line arguments for all operations.  
- **File Open/Close:** Implement functions to open and close `.imgfs` files.  
- **Content Listing:** List headers and metadata stored in the database.  

## Step 2: Create, Delete, and Help
- **Create Database:** Implement functionality to create a new ImgFS file.  
- **Delete Image:** Remove images from the database.  
- **Help Command:** Provide guidance for CLI usage.  

## Step 3: Lazy Resize and Deduplication
- **Adding Resolutions:** Support adding new resolutions for existing images.  
- **Deduplication:** Prevent writing the same image multiple times to save storage.  

## Usage

To quickly test the file system from the command line, follow these steps:

1. Download the project.
2. Navigate to the `done` folder.
3. Compile the CLI part of the project by running:

```
make imgfscmd
```

4. Once compiled, you can interact with the file system using commands that start with `./imgfscmd`, followed by the desired function.

Available commands:

- `list <imgFS_filename>` – Lists the contents of an ImgFS database.  
- `create <imgFS_filename> [options]` – Creates a new ImgFS database.  
- `delete <imgFS_filename> <imgID>` – Deletes an image from the database.  
- `help` – Displays help for the CLI.

Example usage:

```
./imgfscmd list ../provided/tests/data/test02.imgfs
```

This command lists all the images in a prebuilt file system provided as an example.

For more details on the project workflow, processes, and additional features, check the `provided/handouts` folder. It contains extensive documentation on the full creation process and project capabilities.

---

This project was completed as part of the EPFL CS202 Computer Systems course.
