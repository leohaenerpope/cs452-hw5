#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/mutex.h>
#include <linux/string.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("CS452 HW5: scanner");
MODULE_AUTHOR("Professor Buffenbarger, Leo Haener-Pope");

typedef struct {
  dev_t devno;
  struct cdev cdev;
  unsigned char sep[256];
} Device;			/* per-init() data */

typedef struct {
  unsigned char sep[256];
  char *data;
  size_t len, pos;
  int owe_end;
  int expect_seps;
  struct mutex lock;
} File;				/* per-open() data */

static Device device;

// open file and establish mutex
static int open(struct inode *inode, struct file *filp) {
  File *file=kzalloc(sizeof(*file),GFP_KERNEL);
  if (!file) {
    printk(KERN_ERR "%s: kzalloc() failed\n",DEVNAME);
    return -ENOMEM;
  }
  memcpy(file->sep,device.sep,sizeof(file->sep));
  mutex_init(&file->lock);
  filp->private_data=file;
  return 0;
}

// releases memory data (from file) when not needed anymore
static int release(struct inode *inode, struct file *filp) {
  File *file=filp->private_data;
  kfree(file->data);
  mutex_destroy(&file->lock);
  kfree(file);
  return 0;
}

// returning one piece (token, separator, done) each time its called
static ssize_t read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos) {
  File *file=filp->private_data;
  ssize_t ret;
  size_t n=0;

  // making sure mutex is locked
  mutex_lock(&file->lock);

  if (count==0) { ret=0; goto out; }
  if (file->pos==file->len && !file->owe_end) { ret=-ENODATA; goto out; }

  while (file->pos+n<file->len && n<count && !file->sep[(unsigned char)file->data[file->pos+n]])
    n++;

  if (n>0) {
    if (copy_to_user(buf,file->data+file->pos,n)) {
      printk(KERN_ERR "%s: read(): copy_to_user() failed\n",DEVNAME);
      ret=-EFAULT;
      goto out;
    }
    file->pos+=n;
    if (file->pos==file->len) file->owe_end=1;
    ret=n;
    goto out;
  }
  if (file->pos<file->len) file->pos++;
  else file->owe_end=0;
  ret=0;
out:
  mutex_unlock(&file->lock);
  return ret;
}


// empty write after ioctl(0) makes sep set empty 
static ssize_t write(struct file *filp, const char __user *buf,
    size_t count, loff_t *f_pos) {
  File *file=filp->private_data;
  ssize_t ret=count;

  //make sure mutex is locked
  mutex_lock(&file->lock);

  // new table if expect separators, else just do the copy / write out
  if (file->expect_seps) {
    unsigned char newsep[256]={0};
    unsigned char chunk[64];
    size_t done=0;
    while (done<count) {
      size_t n=min(count-done,sizeof(chunk));
      size_t i;
      if (copy_from_user(chunk,buf+done,n)) {
        printk(KERN_ERR "%s: write(): copy_from_user() failed\n",DEVNAME);
        ret=-EFAULT;
        goto out;
      }
      for (i=0;i<n;i++) newsep[chunk[i]]=1;
      done+=n;
    }
    memcpy(file->sep,newsep,sizeof(newsep));
    file->expect_seps=0;
  } else {
    char *p=NULL;
    if (count>0) {
      p=kmalloc(count,GFP_KERNEL);
      if (!p) {
        printk(KERN_ERR "%s: write(): kmalloc(%zu) failed\n",DEVNAME,count);
        ret=-ENOMEM;
        goto out;
      }
      if (copy_from_user(p,buf,count)) {
        printk(KERN_ERR "%s: write(): copy_from_user() failed\n",DEVNAME);
        kfree(p);
        ret=-EFAULT;
        goto out;
      }
    }
    kfree(file->data);
    file->data=p;
    file->len=count;
    file->pos=0;
    file->owe_end=0;
  }
out:
  mutex_unlock(&file->lock);
  return ret;
}

// just sets expect separators data to 1
static long ioctl(struct file *filp, unsigned int cmd, unsigned long arg) {
  File *file=filp->private_data;
  if (cmd!=0) {
    printk(KERN_ERR "%s: ioctl(): unsupported request %u\n",DEVNAME,cmd);
    return -ENOTTY;
  }
  mutex_lock(&file->lock);
  file->expect_seps=1;
  mutex_unlock(&file->lock);
  return 0;
}

static struct file_operations ops={
  .open=open,
  .release=release,
  .read=read,
  .write=write,
  .unlocked_ioctl=ioctl,
  .owner=THIS_MODULE
};

// goes through 
static int __init my_init(void) {
  const char *defs=" \t\n:";
  int err;
  memset(device.sep,0,sizeof(device.sep));
  for (; *defs; defs++) device.sep[(unsigned char)*defs]=1;
  err=alloc_chrdev_region(&device.devno,0,1,DEVNAME);
  if (err<0) {
    printk(KERN_ERR "%s: alloc_chrdev_region() failed\n",DEVNAME);
    return err;
  }
  cdev_init(&device.cdev,&ops);
  device.cdev.owner=THIS_MODULE;
  err=cdev_add(&device.cdev,device.devno,1);
  if (err) {
    printk(KERN_ERR "%s: cdev_add() failed\n",DEVNAME);
    unregister_chrdev_region(device.devno,1);
    return err;
  }
  printk(KERN_INFO "%s: init\n",DEVNAME);
  return 0;
}

// (freeing handled with release)
static void __exit my_exit(void) {
  cdev_del(&device.cdev);
  unregister_chrdev_region(device.devno,1);
  printk(KERN_INFO "%s: exit\n",DEVNAME);
}

module_init(my_init);
module_exit(my_exit);
