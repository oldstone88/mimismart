/*
{
  desc:"Оазис 5",
  tag:"import-script",
  target:"RS485",
  selectArea:true,
  addItems:[
    {tag:"item", id:"%TARGET%", name:"Вентиляция", "sub-id":"%SUBID01%", "type":"conditioner", "t-min":"1", "t-delta":"29", "vane-ver":"0x00", "vane-hor":"0x00", "funs":"0x0E"},
  ],
  vars:[
    {name:"RS485",type:"devices-list",required:true,width:600,filter:["com-port"],desc:"РСка",descWidth:100},
    {name:"Address1",type:"number",min:"1",max:"127",required:true,defaultValue:"1",desc:"Адрес Modbus"},
    {name:"V00",type:"hidden",value:"%TARGET%:%SUBID01%"},
  ]
}
*/

u8 cond[5]={0, 0, 0, 0, 0};
u8 write=0;
u8 NeedSend=0;
u8 SendNext=0;
u8 zapr=0;
u16 temp=0;

u8 readOn[8]={Address1, 0x04, 0x00, 0x02, 0x00, 0x01, 0xCC, 0x16};
u8 readSpeed[8]={Address1, 0x04, 0x00, 0x19, 0x00, 0x01, 0xCC, 0x16};
u8 readTemp[8]={Address1, 0x03, 0x00, 0x1F, 0x00, 0x01, 0xCC, 0x16};
u8 writecond[8]={Address1, 0x06, 0x00, 0x02, 0x00, 0x00, 0xCC, 0x16};

void startread()
{
  write=0;
}

//Последовательная отправка параметров: питание -> температура -> скорость
void send()
{
  cancelDelayedCall(send);

  if(NeedSend)
  {
    getStatus(V00, &cond);
    if(SendNext==0) SendNext=3;

    //ВКЛ-ВЫКЛ
    if(SendNext==3)
    {
      writecond[3]=0x02;
      writecond[4]=0x00;
      writecond[5]=(cond[0]%2)?1:0;
    } else
    //Температура
    if(SendNext==2)
    {
      temp=(cond[1]+1)*10;
      writecond[3]=0x1F;
      writecond[4]=(temp>>8)&0xFF;
      writecond[5]=temp&0xFF;
    } else
    //Скорость: в приложении 0–2, в Modbus 1–3
    if(SendNext==1)
    {
      writecond[3]=0x20;
      writecond[4]=0x00;
      writecond[5]=cond[4]+1;
    }

    write=1;
    if(SendNext<4 && SendNext>0)
    {
      setStatus(RS485, &writecond);
      SendNext-=1;
    }

    if(!SendNext) NeedSend=0;
    if(NeedSend) delayedCallMs(send,500);
    else delayedCall(startread, 10);
  }
}

V-ID/V00
{
  if(senderId()!=exciterId())
  {
    write=1;
    SendNext=3;
    NeedSend=1;
    cancelDelayedCall(send);
    delayedCall(send,1);
  }
}

//Опрос вентиляции
V-ID/s:5
{
  if(write==0)
  {
    if(zapr==0)
    {
      setStatus(RS485, &readOn);
      zapr=1;
    } else
    if(zapr==1)
    {
      setStatus(RS485, &readSpeed);
      zapr=2;
    } else
    {
      setStatus(RS485, &readTemp);
      zapr=0;
    }
  }
}

//Вывод ответов RS485 в лог
void stat()
{
  u8 res[100]="";
  u8 *st=opt;
  u8 i=0;
  sprintf(res,"%d ",optl);
  for(i=0; i<optl; ++i)
  {
    sprintf(res+strlen(res)," %x",st[i]);
  }
  sprintf(res+strlen(res),"\10");
  srvError(&res);
}

//Обратная связь
V-ID/RS485
{
  //Ответ на чтение одного регистра: адрес, функция, 2 байта данных, CRC
  if(optl==7 && opt(0)==Address1)
  {
    getStatus(V00, &cond);

    //ВКЛ-ВЫКЛ
    if(zapr==1 && opt(1)==0x04)
    {
      cond[0]=opt(4)&1;
      setStatus(V00, &cond);
    } else
    //Скорость
    if(zapr==2 && opt(1)==0x04)
    {
      if(opt(4)==1) cond[4]=0;
      else if(opt(4)==2) cond[4]=1;
      else if(opt(4)==3) cond[4]=2;
      else cond[4]=0;
      setStatus(V00, &cond);
    } else
    //Температура
    if(zapr==0 && opt(1)==0x03)
    {
      temp=(opt(3)<<8)|opt(4);
      cond[1]=(temp>=10)?(temp/10)-1:0;
      setStatus(V00, &cond);
    }
  }

  #ifdef DEBUG stat(); #endif
}
