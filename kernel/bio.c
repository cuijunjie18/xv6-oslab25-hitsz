// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"


// Hash相关
#define NHASH 13 // Hash桶的数量
#define HASH(id) (id % NHASH) // hash函数

struct hashbuf{
  struct spinlock lock;
  struct buf head;
};

struct {
  struct buf buf[NBUF]; // 真实buf
  struct hashbuf hash_buf[NHASH]; // 将buf分散到hash桶
} bcache;

void
binit(void)
{
  struct buf *b;

  // Init hash_buf
  for (int i = 0; i < NHASH; i++){
    initlock(&bcache.hash_buf[i].lock,"bcache");
    bcache.hash_buf[i].head.next = &bcache.hash_buf[i].head;
    bcache.hash_buf[i].head.prev = &bcache.hash_buf[i].head;
  }

  // 先将所有的buffer挂载到hash_buf[0]
  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->next = bcache.hash_buf[0].head.next;
    b->prev = &bcache.hash_buf[0].head;
    initsleeplock(&b->lock, "buffer");
    bcache.hash_buf[0].head.next->prev = b;
    bcache.hash_buf[0].head.next = b;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  int id = HASH(blockno);

  acquire(&bcache.hash_buf[id].lock);

  // Is the block already cached?
  for(b = bcache.hash_buf[id].head.next; b != &bcache.hash_buf[id].head; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.hash_buf[id].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.
  b = 0;
  struct buf* tmp = 0; // 用于找最早的时间戳的
  for (int i = id,j = 0; j != NHASH; i = (i + 1) % NHASH){
    j++; // 用于判断是否全部哈希桶遍历完
    if(i != id) {
      if(!holding(&bcache.hash_buf[i].lock))
        acquire(&bcache.hash_buf[i].lock);
      else
        continue;
    }

    // LRU替换机制实现
    for (tmp = bcache.hash_buf[i].head.next; tmp != &bcache.hash_buf[i].head; tmp = tmp->next){
      if (tmp->refcnt == 0 && (b == 0 || tmp->timestamp < b->timestamp)) b = tmp; // 替换
    }

    // 找到替换的
    if (b){
      if (i != id){ // 窃取其他hash_buf中的buf
        b->prev->next = b->next;
        b->next->prev = b->prev;
        b->next = bcache.hash_buf[id].head.next;
        b->prev = &bcache.hash_buf[id].head;
        bcache.hash_buf[id].head.next->prev = b;
        bcache.hash_buf[id].head.next = b;
        release(&bcache.hash_buf[i].lock); // 不要忘记释放其他哈希桶的lock
      }

      b->valid = 0;
      b->refcnt = 1;
      b->dev = dev;
      b->blockno = blockno;

      release(&bcache.hash_buf[id].lock);
      acquiresleep(&b->lock); // 记得获取锁
      return b;
    }else{
      if (i != id) release(&bcache.hash_buf[i].lock);
    }
  }
  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  int id = HASH(b->blockno);
  releasesleep(&b->lock);

  acquire(&bcache.hash_buf[id].lock);
  b->refcnt--;

  // 使用时间戳实现LRU(仅在使用完buf更新时间戳)
  acquire(&tickslock);
  b->timestamp = ticks;
  release(&tickslock);
  
  release(&bcache.hash_buf[id].lock);
}

void
bpin(struct buf *b) {
  int id = HASH(b->blockno);
  acquire(&bcache.hash_buf[id].lock);
  b->refcnt++;
  release(&bcache.hash_buf[id].lock);
}

void
bunpin(struct buf *b) {
  int id = HASH(b->blockno);
  acquire(&bcache.hash_buf[id].lock);
  b->refcnt--;
  release(&bcache.hash_buf[id].lock);
}