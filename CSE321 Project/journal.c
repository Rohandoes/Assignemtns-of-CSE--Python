#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FS_MAGIC 0x56534653U

#define BLOCK_SIZE        4096U
#define INODE_SIZE        128U
#define DIRECT_POINTERS   8U
#define JOURNAL_BLOCK_IDX 1U
#define JOURNAL_BLOCKS    16U
#define INODE_BLOCKS      2U
#define DATA_BLOCKS       64U
#define INODE_BMAP_IDX    (JOURNAL_BLOCK_IDX + JOURNAL_BLOCKS)
#define DATA_BMAP_IDX     (INODE_BMAP_IDX + 1U)
#define INODE_START_IDX   (DATA_BMAP_IDX + 1U)
#define DATA_START_IDX    (INODE_START_IDX + INODE_BLOCKS)
#define TOTAL_BLOCKS      (DATA_START_IDX + DATA_BLOCKS)
#define DEFAULT_IMAGE "vsfs.img"

enum record_type { RECORD_DATA = 1, RECORD_COMMIT = 2 };

struct superblock {
    uint32_t magic, block_size, total_blocks, inode_count;
    uint32_t journal_block, inode_bitmap, data_bitmap, inode_start, data_start;
    uint8_t _pad[128 - 9*4];
};

struct inode {
    uint16_t type, links;
    uint32_t size;
    uint32_t direct[DIRECT_POINTERS];
    uint32_t ctime, mtime;
    uint8_t _pad[128 - (2+2+4 + 8*4 + 4+4)];
};

struct dirent {
    uint32_t inode;
    char name[28];
};

struct journal_header {
    char magic[4];
    uint32_t nbytes_used;
    uint8_t _pad[BLOCK_SIZE - 8];
};

struct record_header {
    uint32_t type;
    uint32_t size;
};

static void die(const char *msg) { perror(msg); exit(EXIT_FAILURE); }

static void pread_block(int fd, uint32_t blk, void *buf) {
    if (pread(fd, buf, BLOCK_SIZE, (off_t)blk * BLOCK_SIZE) != BLOCK_SIZE)
        die("pread");
}

static void pwrite_block(int fd, uint32_t blk, void *buf) {
    if (pwrite(fd, buf, BLOCK_SIZE, (off_t)blk * BLOCK_SIZE) != BLOCK_SIZE)
        die("pwrite");
}

static void set_bitmap(uint8_t *bitmap, uint32_t index) {
    bitmap[index / 8] |= (1U << (index % 8));
}

static int find_free_bit(uint8_t *bitmap, uint32_t max_bits) {
    for (uint32_t i = 0; i < max_bits; ++i)
        if ((bitmap[i/8] & (1U << (i%8))) == 0)
            return i;
    return -1;
}

static void append_journal_data(int fd, struct journal_header *jh, uint32_t target_block, void *block_data) {
    uint32_t offset = jh->nbytes_used;
    if (offset + sizeof(struct record_header) + 4 + BLOCK_SIZE > BLOCK_SIZE*JOURNAL_BLOCKS) {
        fprintf(stderr, "Journal full, run install first.\n");
        exit(1);
    }

    struct record_header rh = { RECORD_DATA, sizeof(rh) + 4 + BLOCK_SIZE };
    if (pwrite(fd, &rh, sizeof(rh), (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset) != sizeof(rh))
        die("pwrite record_header");
    offset += sizeof(rh);

    if (pwrite(fd, &target_block, sizeof(target_block), (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset) != sizeof(target_block))
        die("pwrite target_block");
    offset += sizeof(target_block);

    if (pwrite(fd, block_data, BLOCK_SIZE, (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset) != BLOCK_SIZE)
        die("pwrite block_data");
    offset += BLOCK_SIZE;

    jh->nbytes_used = offset;
    if (pwrite(fd, jh, sizeof(*jh), JOURNAL_BLOCK_IDX*BLOCK_SIZE) != sizeof(*jh))
        die("update journal header");
}

static void append_journal_commit(int fd, struct journal_header *jh) {
    uint32_t offset = jh->nbytes_used;
    struct record_header rh = { RECORD_COMMIT, sizeof(rh) };
    if (offset + sizeof(rh) > BLOCK_SIZE*JOURNAL_BLOCKS) {
        fprintf(stderr, "Journal full, cannot commit.\n");
        exit(1);
    }
    if (pwrite(fd, &rh, sizeof(rh), (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset) != sizeof(rh))
        die("pwrite commit");
    jh->nbytes_used += sizeof(rh);
    if (pwrite(fd, jh, sizeof(*jh), JOURNAL_BLOCK_IDX*BLOCK_SIZE) != sizeof(*jh))
        die("update journal header");
}

static void command_create(const char *fname) {
    int fd = open(DEFAULT_IMAGE, O_RDWR);
    if (fd < 0) die("open");

    struct journal_header jh;
    pread_block(fd, JOURNAL_BLOCK_IDX, &jh);
    if (memcmp(jh.magic, "JRNL", 4) != 0) {
        memset(&jh, 0, sizeof(jh));
        memcpy(jh.magic, "JRNL", 4);
        jh.nbytes_used = sizeof(jh);
        pwrite_block(fd, JOURNAL_BLOCK_IDX, &jh);
    }

    uint8_t inode_bitmap[BLOCK_SIZE], data_bitmap[BLOCK_SIZE];
    pread_block(fd, INODE_BMAP_IDX, inode_bitmap);
    pread_block(fd, DATA_BMAP_IDX, data_bitmap);

    uint8_t inode_area[INODE_BLOCKS*BLOCK_SIZE];
    for (uint32_t i = 0; i < INODE_BLOCKS; ++i)
        pread_block(fd, INODE_START_IDX + i, inode_area + i*BLOCK_SIZE);
    struct inode *inodes = (struct inode *)inode_area;

    // pick free inode
    int free_inode = find_free_bit(inode_bitmap, (INODE_BLOCKS*BLOCK_SIZE)/INODE_SIZE);
    if (free_inode < 0) { fprintf(stderr, "No free inode\n"); exit(1); }

    // mark inode allocated in bitmap
    set_bitmap(inode_bitmap, free_inode);

    // read root directory
    uint8_t root_block[BLOCK_SIZE];
    pread_block(fd, DATA_START_IDX, root_block);
    struct dirent *root_dir = (struct dirent *)root_block;

    // find free directory slot after "." and ".."
    int dir_slot = -1;
    for (int i = 2; i < BLOCK_SIZE/sizeof(struct dirent); ++i)
        if (root_dir[i].inode == 0) { dir_slot = i; break; }
    if (dir_slot < 0) { fprintf(stderr,"No free dir entry\n"); exit(1); }

    // initialize inode
    inodes[free_inode].type = 1;        // regular file
    inodes[free_inode].links = 0;       // directory refs counted separately
    inodes[free_inode].size = 0;
    inodes[free_inode].ctime = inodes[free_inode].mtime = (uint32_t)time(NULL);
    memset(inodes[free_inode].direct, 0, sizeof(inodes[free_inode].direct));

    // update root directory entry
    root_dir[dir_slot].inode = free_inode;
    strncpy(root_dir[dir_slot].name, fname, sizeof(root_dir[dir_slot].name)-1);
    root_dir[dir_slot].name[sizeof(root_dir[dir_slot].name)-1] = '\0';

    // append inode bitmap to journal
    append_journal_data(fd, &jh, INODE_BMAP_IDX, inode_bitmap);

    // append inode block containing the new inode
    uint32_t inode_block_offset = free_inode / (BLOCK_SIZE/INODE_SIZE);
    append_journal_data(fd, &jh, INODE_START_IDX + inode_block_offset,
                        inode_area + inode_block_offset*BLOCK_SIZE);

    // append root directory block
    append_journal_data(fd, &jh, DATA_START_IDX, root_block);

    // commit
    append_journal_commit(fd, &jh);

    close(fd);
    printf("Logged creation of '%s' to journal..\n", fname);
}

static void command_install(void) {
    int fd = open(DEFAULT_IMAGE, O_RDWR);
    if (fd < 0) die("open");

    struct journal_header jh;
    pread_block(fd, JOURNAL_BLOCK_IDX, &jh);
    if (memcmp(jh.magic, "JRNL", 4) != 0 || jh.nbytes_used == sizeof(jh)) {
        fprintf(stderr,"No journal to install\n");
        exit(1);
    }

    uint32_t offset = sizeof(jh);
    int files_installed = 0;  // count installed files

    while (offset < jh.nbytes_used) {
        struct record_header rh;
        pread(fd, &rh, sizeof(rh), (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset);
        offset += sizeof(rh);

        if (rh.type == RECORD_DATA) {
            uint32_t target;
            uint8_t buf[BLOCK_SIZE];

            pread(fd, &target, sizeof(target), (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset);
            offset += sizeof(target);
            pread(fd, buf, BLOCK_SIZE, (off_t)JOURNAL_BLOCK_IDX*BLOCK_SIZE + offset);
            offset += BLOCK_SIZE;

            pwrite_block(fd, target, buf);

            // Count files by detecting root directory block update
            if (target == DATA_START_IDX) files_installed++;
        } else if (rh.type == RECORD_COMMIT) {
            // nothing extra
        } else {
            fprintf(stderr,"Unknown journal record type %u\n", rh.type);
            break;
        }
    }

    // Clear journal after install
    memset(&jh, 0, sizeof(jh));
    memcpy(jh.magic, "JRNL", 4);
    jh.nbytes_used = sizeof(jh);
    pwrite_block(fd, JOURNAL_BLOCK_IDX, &jh);

    close(fd);
    printf("Installed %d committed transactions from journal.\n", files_installed);
}


int main(int argc, char *argv[]) {
    if (argc < 2) { fprintf(stderr,"Usage: %s <create|install> [name]\n", argv[0]); return 1; }

    if (strcmp(argv[1],"create") == 0) {
        if (argc < 3) { fprintf(stderr,"Usage: %s create <name>\n", argv[0]); return 1; }
        command_create(argv[2]);
    } else if (strcmp(argv[1],"install") == 0) {
        command_install();
    } else {
        fprintf(stderr,"Unknown command '%s'\n", argv[1]);
        return 1;
    }
    return 0;
}
