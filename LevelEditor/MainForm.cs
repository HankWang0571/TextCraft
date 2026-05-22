using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

namespace LevelEditor
{
    // 自定义结构体（对应原C++结构体）
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    public struct LevelFileHeader
    {
        public int colorCount;
        public int stringTableSize;
        public int attributeCount;
        public int modelCount;
        public int imageCount;
    }

    public struct LevelModelAttribute
    {
        public int keyEntry;
        public int value;

        public LevelModelAttribute(int key, int value)
        {
            this.keyEntry = key;
            this.value = value;
        }
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    public struct LevelModelHeader
    {
        public int nameEntry;
        public int attriEntry;
        public int attriCount;
        public int imageEntry;
        public int imageCount;
    }

    [StructLayout(LayoutKind.Sequential, Pack = 1)]
    public struct RichTextColor
    {
        byte r;
        byte g;
        byte b;

        public RichTextColor(Color color)
        {
            r = color.R;
            g = color.G;
            b = color.B;
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct RichTextChar
    {
        public byte c;
        public byte i;

        public RichTextChar(int ch, int index)
        {
            if (ch >= 256)
            {
                throw new ArgumentException("Support ASCII char only");
            }
            if (index >= 256)
            {
                throw new ArgumentException("Color count exceed 256");
            }

            c = (byte)ch;
            i = (byte)index;
        }
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
    public struct LevelImageHeader
    {
        public int start;
        public int end;
        public int w;
        public int h;
        public int placeholder; // 32位对齐占位符
    }

    public partial class MainForm : Form
    {
        // 常量 + API 导入
        private const int EM_AUTOURLDETECT = 0x045B;

        [DllImport("user32.dll", CharSet = CharSet.Auto)]
        private static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wParam, IntPtr lParam);

        Dictionary<string, int> stringTable = new Dictionary<string, int>();
        int stringTableSize = 0;

        int AddStringToTable(string text)
        {
            if (!stringTable.ContainsKey(text))
            {
                stringTable.Add(text, stringTableSize);
                stringTableSize += text.Length + 1; // 包括结尾的\0
            }

            return stringTable[text];
        }

        public MainForm()
        {
            InitializeComponent();

            // 句柄创建后关闭自动链接
            richTextBox1.HandleCreated += (s, e) => {
                SendMessage(richTextBox1.Handle, EM_AUTOURLDETECT, IntPtr.Zero, IntPtr.Zero);
            };
        }

        #region 按钮事件
        private void btnFontColor_Click(object sender, EventArgs e)
        {
            if (colorDialog1.ShowDialog() == DialogResult.OK)
            {
                richTextBox1.SelectionColor = colorDialog1.Color;
            }
        }

        private void btnSave_Click(object sender, EventArgs e)
        {
            saveFileDialog1.Filter = "Rich Text Format|*.rtf";
            if (saveFileDialog1.ShowDialog() == DialogResult.OK && !string.IsNullOrEmpty(saveFileDialog1.FileName))
            {
                // 保存RTF文件
                richTextBox1.SaveFile(saveFileDialog1.FileName);
                // 转换为二进制文件（修复原代码Concat错误）
                string binFileName = Path.ChangeExtension(saveFileDialog1.FileName, ".bin");
                TransferToBinary(binFileName);
            }
        }

        private void btnOpen_Click(object sender, EventArgs e)
        {
            if (openFileDialog1.ShowDialog() == DialogResult.OK && !string.IsNullOrEmpty(openFileDialog1.FileName))
            {
                richTextBox1.LoadFile(openFileDialog1.FileName);
            }
        }

        private void btnBackColor_Click(object sender, EventArgs e)
        {
            if (colorDialog1.ShowDialog() == DialogResult.OK)
            {
                richTextBox1.SelectionBackColor = colorDialog1.Color;
            }
        }

        private void btnFont_Click(object sender, EventArgs e)
        {
            if (fontDialog1.ShowDialog() == DialogResult.OK)
            {
                richTextBox1.SelectionFont = fontDialog1.Font;
            }
        }
        #endregion

        #region 核心转换逻辑
        private void TransferToBinary(string outputPath)
        {
            string text = richTextBox1.Text;
            int length = text.Length;
            if (length == 0) return;

            List<Color> colorTable = new List<Color>();
            colorTable.Add(Color.Empty);

            // 1. 转换富文本为RichTextChar数组
            RichTextChar[] rtfChars = new RichTextChar[length];
            List<int> notAscii = new List<int>();
            for (int i = 0; i < length; i++)
            {
                richTextBox1.Select(i, 1);
                int ch = text[i];
                Color color = richTextBox1.SelectionColor;

                int index = colorTable.IndexOf(color);
                if(index < 0)
                {
                    colorTable.Add(color);
                    index = colorTable.Count - 1;
                }

                rtfChars[i] = new RichTextChar(ch, index);
                if(ch >= 127 && notAscii.IndexOf(ch) < 0)
                {
                    notAscii.Add(ch);
                }
            }

            string notAsciiString = "";
            foreach(var ch in notAscii)
            {
                notAsciiString += $"{ch} ";
            }
            //MessageBox.Show(notAsciiString);

            int colorPadCount = (4 - (colorTable.Count * 3) % 4) % 4; // 计算颜色表填充字节数，确保后续数据32位对齐
            for(int i = 0; i < colorPadCount; i++)
            {
                colorTable.Add(Color.Empty); // 填充空颜色
            }

            // 2. 解析Model和Image
            List<LevelModelAttribute> allAttributes = new List<LevelModelAttribute>(); // 暂存所有属性，后续写入文件
            LevelFileHeader fileHeader = new LevelFileHeader();
            List<LevelModelHeader> modelHeaders = new List<LevelModelHeader>();
            List<LevelImageHeader> imageHeaders = new List<LevelImageHeader>();
            stringTable.Clear();
            stringTableSize = 0;
            int start = 0;
            while ((start = text.IndexOf("Model=", start)) >= 0)
            {
                LevelModelHeader modelHeader = new LevelModelHeader();

                // 解析Model名称和属性
                int end = text.IndexOf('\n', start);
                if (end < 0) end = text.Length;

                modelHeader.attriEntry = allAttributes.Count; // 属性起始位置
                string line = text.Substring(start + 6, end - start - 6).Trim();

                int attrStart = line.IndexOf("{");
                string name = attrStart > 0 ? line.Substring(0, attrStart) : line;
                modelHeader.nameEntry = AddStringToTable(name);

                //Debug.WriteLine($"Model {name}, entry {modelHeader.nameEntry}");

                if (attrStart >= 0)
                {
                    int attrEnd = line.IndexOf("}", attrStart);
                    if (attrEnd >= 0)
                    {
                        var attributes = line.Substring(attrStart + 1, attrEnd - attrStart - 1).Replace(" ","");
                        var attrPairs = attributes.Split(new char[] { ',' }, StringSplitOptions.RemoveEmptyEntries);

                        for(int i = 0; i < attrPairs.Length; i++)
                        {
                            var pair = attrPairs[i].Split(new char[] { '=' }, StringSplitOptions.RemoveEmptyEntries);
                            if (pair.Length == 2)
                            {
                                int key = AddStringToTable(pair[0]);
                                int value = 0;
                                if (!int.TryParse(pair[1], out value))
                                {
                                    float floatValue = 0;
                                    if (float.TryParse(pair[1], out floatValue)) // 按浮点数处理
                                    {
                                        value = (int)(floatValue * 1000000);
                                    }
                                    else // 按字符串处理
                                    {
                                        value = AddStringToTable(pair[1]);
                                    }
                                }

                                allAttributes.Add(new LevelModelAttribute(key, value));
                            }
                        }
                    }
                }

                modelHeader.attriCount = allAttributes.Count - modelHeader.attriEntry;

                // 解析Image
                modelHeader.imageEntry = imageHeaders.Count;
                int imageStart = end;
                int nextModel = text.IndexOf("Model=", end);
                if (nextModel < 0) nextModel = text.Length;

                while ((imageStart = text.IndexOf("Image=", imageStart, nextModel - imageStart)) >= 0)
                {
                    LevelImageHeader imageHeader = new LevelImageHeader();
                    end = text.IndexOf('\n', imageStart);
                    if (end < 0) end = nextModel;

                    string imageName = text.Substring(imageStart + 6, end - imageStart - 6).Trim();
                    imageHeader.start = end;
                    imageHeader.end = text.IndexOf("Image=", end, nextModel - end);
                    if (imageHeader.end < 0) imageHeader.end = nextModel;

                    imageHeaders.Add(imageHeader);
                    modelHeader.imageCount++;
                    imageStart++;
                }

                // 无Image标志的，默认1个Image
                if (modelHeader.imageCount == 0)
                {
                    LevelImageHeader defaultImage = new LevelImageHeader();
                    defaultImage.start = end;
                    defaultImage.end = nextModel;
                    imageHeaders.Add(defaultImage);
                    modelHeader.imageCount = 1;
                }

                modelHeaders.Add(modelHeader);
                start = end;
            }

            if(stringTableSize % 4 != 0)
            {
                int padding = 4 - (stringTableSize % 4);
                string pad = new string('=', padding - 1);
                AddStringToTable(pad);
            }

            fileHeader.colorCount = colorTable.Count;
            fileHeader.stringTableSize = stringTableSize;
            fileHeader.attributeCount = allAttributes.Count;
            fileHeader.modelCount = modelHeaders.Count;
            fileHeader.imageCount = imageHeaders.Count;

            // 3. 写入二进制文件
            using (FileStream fs = new FileStream(outputPath, FileMode.Create, FileAccess.Write))
            using (BinaryWriter bw = new BinaryWriter(fs))
            {
                // 写入文件头
                WriteStruct(bw, fileHeader);

                // 写入颜色表
                foreach (var color in colorTable)
                {
                    WriteStruct(bw, new RichTextColor(color));
                }

                // 写入字符串表
                Encoding latin1 = Encoding.GetEncoding("ISO-8859-1");
                foreach (var item in stringTable)
                {
                    byte[] strBytes = latin1.GetBytes(item.Key + "\0");
                    bw.Write(strBytes);
                }

                // 写入属性表
                foreach (var attr in allAttributes)
                {
                    WriteStruct(bw, attr);
                }

                // 写入Model头
                foreach (var model in modelHeaders)
                {
                    WriteStruct(bw, model);
                }

                // 计算偏移 + 写入Image头
                int offset = 0;
                List<RichTextChar[]> imageTexts = new List<RichTextChar[]>(); // 暂存Image文本数据
                for (int i = 0; i < imageHeaders.Count; i++)
                {
                    var imageHeader = imageHeaders[i];
                    var image = ParseImage(ref imageHeader, rtfChars);
                    imageHeader.start = offset;
                    offset += imageHeader.w * imageHeader.h;
                    imageHeader.end = offset;

                    WriteStruct(bw, imageHeader);
                    imageTexts.Add(image);
                }

                // 写入Image文本数据
                foreach (var textArr in imageTexts)
                {
                    foreach (var ch in textArr)
                    {
                        WriteStruct(bw, ch);
                    }
                }
            }
        }

        // 解析图像
        private RichTextChar[] ParseImage(ref LevelImageHeader header, RichTextChar[] original)
        {
            int i = 0, j = 0;
            int top = 65536, bottom = 0;
            int left = 65536, right = 0;

            // 计算文本边界
            for (int idx = header.start; idx < header.end; idx++)
            {
                RichTextChar p = original[idx];
                if (p.c == '\n')
                {
                    j++;
                    i = 0;
                    continue;
                }
                if (p.c != ' ')
                {
                    left = Math.Min(left, i);
                    right = Math.Max(right, i);
                    top = Math.Min(top, j);
                    bottom = Math.Max(bottom, j);
                }
                i++;
            }

            header.h = bottom - top + 1;
            if (header.h <= 0) throw new InvalidDataException("Image height must be >0");

            header.w = right - left + 1;
            if (header.w <= 0) throw new InvalidDataException("Image width must be >0");

            // 初始化Image文本数组
            RichTextChar[] text = new RichTextChar[header.w * header.h];
            for (int idx = 0; idx < text.Length; idx++)
            {
                text[idx] = new RichTextChar(' ', 0);
            }

            // 填充有效字符
            i = 0; j = 0;
            for (int idx = header.start; idx < header.end; idx++)
            {
                RichTextChar p = original[idx];
                if (p.c == '\n')
                {
                    j++;
                    i = 0;
                    continue;
                }
                if (p.c != ' ')
                {
                    int pos = (j - top) * header.w + (i - left);
                    if (pos >= 0 && pos < text.Length)
                    {
                        text[pos] = p;
                    }
                }
                i++;
            }

            // 行掩码处理
            for (i = 0; i < header.h; i++)
            {
                left = 65536; right = 0;
                for (j = 0; j < header.w; j++)
                {
                    if (text[i * header.w + j].c != ' ')
                    {
                        left = Math.Min(left, j);
                        right = Math.Max(right, j);
                    }
                }
                for (j = left; j <= right; j++)
                {
                    if(text[i * header.w + j].i == 0)
                    {
                        text[i * header.w + j].i = 1; // 空格颜色需要设置为1，表示掩码有效
                    }
                }
            }

            // 列掩码处理
            for (i = 0; i < header.w; i++)
            {
                top = 65536; bottom = 0;
                for (j = 0; j < header.h; j++)
                {
                    if (text[j * header.w + i].c != ' ')
                    {
                        top = Math.Min(top, j);
                        bottom = Math.Max(bottom, j);
                    }
                }
                if (top > bottom) continue;
                for (j = 0; j < top; j++)
                {
                    text[j * header.w + i].i = 0;
                }
            }

            return text;
        }
        #endregion

        #region 辅助函数
        // 结构体写入BinaryWriter
        private void WriteStruct<T>(BinaryWriter writer, T structure) where T : struct
        {
            int size = Marshal.SizeOf(structure);
            IntPtr ptr = Marshal.AllocHGlobal(size);
            try
            {
                Marshal.StructureToPtr(structure, ptr, false);
                byte[] buffer = new byte[size];
                Marshal.Copy(ptr, buffer, 0, size);
                writer.Write(buffer);
            }
            finally
            {
                Marshal.FreeHGlobal(ptr);
            }
        }
        #endregion
    }
}